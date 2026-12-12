// SPDX-License-Identifier: LGPL-3.0-only
// Port of minihud.renderer.RenderContainer and the renderer related parts of
// minihud.config.RendererToggle / minihud.event.RenderHandler and
// WorldLoadListener (maruohon/minihud, LGPL-3.0).
#include "render/Overlays.h"
#include "render/TextPlates.h"

#include <cstdio>

#include "ll/api/event/EventBus.h"
#include "ll/api/event/world/BlockChangedEvent.h"

#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/block/Block.h"

#include "config/Configs.h"
#include "config/Values.h"
#include "data/DataStorage.h"
#include "data/PositionData.h"
#include "data/StructureData.h"
#include "gui/MessageOverlay.h"
#include "mod/Events.h"
#include "render/WorldRenderer.h"
#include "util/Lang.h"

namespace minihud::render::overlays {

namespace {

struct Instances {
    OverlayRendererBeaconRange            beaconRange;
    OverlayRendererBlockGrid              blockGrid;
    OverlayRendererLightLevel             lightLevel;
    OverlayRendererRandomTickableChunks   randomTicksFixed{Renderer::RANDOM_TICKS_FIXED};
    OverlayRendererRandomTickableChunks   randomTicksPlayer{Renderer::RANDOM_TICKS_PLAYER};
    OverlayRendererRegion                 regionFiles;
    OverlayRendererSlimeChunks            slimeChunks;
    OverlayRendererSpawnableChunks        spawnableChunksFixed{Renderer::SPAWNABLE_CHUNKS_FIXED};
    OverlayRendererSpawnableChunks        spawnableChunksPlayer{Renderer::SPAWNABLE_CHUNKS_PLAYER};
    OverlayRendererSpawnableColumnHeights spawnableColumnHeights;
    OverlayRendererSpawnerPositions       spawnerPositions;
    OverlayRendererStructures             structures;
    OverlayRendererWaterFalls             waterFalls;
    OverlayRendererBiomeBorders           biomeBorders;
    OverlayRendererConduitRange           conduitRange;
    OverlayRendererLightningRodRange      lightningRodRange;
    OverlayRendererVillagerInfo           villagerInfo;
    OverlayRendererVillages               villages;
    OverlayRendererDebug                  debugCollision{Renderer::DEBUG_BLOCK_COLLISION_BOXES};
    OverlayRendererDebug                  debugSolidFaces{Renderer::DEBUG_BLOCK_SOLID_FACES};
    OverlayRendererDebug                  debugHeightMap{Renderer::DEBUG_HEIGHT_MAP};
    OverlayRendererDebug                  debugWater{Renderer::DEBUG_WATER};
    OverlayRendererDebug                  debugChunkBorder{Renderer::DEBUG_CHUNK_BORDER};
    OverlayRendererDebug                  debugLava{Renderer::DEBUG_LAVA};
    OverlayRendererDebug                  debugBlockLight{Renderer::DEBUG_BLOCK_LIGHT};
    OverlayRendererDebug                  debugSkyLight{Renderer::DEBUG_SKY_LIGHT};

    std::vector<BaseOverlayRenderer*> all() {
        return {&beaconRange,          &blockGrid,          &lightLevel,     &randomTicksFixed,       &randomTicksPlayer, &regionFiles,
                &slimeChunks,          &spawnableChunksFixed, &spawnableChunksPlayer, &spawnableColumnHeights, &spawnerPositions,
                &structures,           &waterFalls,         &biomeBorders,   &conduitRange,           &lightningRodRange, &villagerInfo, &villages,
                &debugCollision,       &debugSolidFaces,    &debugHeightMap, &debugWater,
                &debugChunkBorder,     &debugLava,          &debugBlockLight, &debugSkyLight};
    }
};

Instances& inst() {
    static Instances i;
    return i;
}

ll::event::ListenerPtr gBlockListener;
bool                   gRegistered = false;

std::string fmt2(double v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f", v);
    return buf;
}

void showMessage(std::string const& text) { gui::MessageOverlay::get().add(text, 5000); }

// Hotkey callbacks of the fixed position renderers: like Java, turning one
// on through its hotkey uses the camera entity's position, and says so.
void setupFixedRendererHotkeys() {
    {
        RendererToggle& t = renderer(Renderer::SPAWNABLE_CHUNKS_FIXED);
        t.getHotkeyConfig().getKeyBind().setCallback([&t](KeyAction) {
            t.getBooleanConfig().toggleBooleanValue();
            if (t.isRendererEnabled()) {
                OverlayContext const ctx = currentOverlayContext();
                BPos const           p   = ctx.entityBlockPos;
                inst().spawnableChunksFixed.setNewPos(p);
                showMessage(tr(
                    "minihud.message.info.toggled_renderer_on_using_block_position",
                    {t.getDisplayName(), std::to_string(p.x), std::to_string(p.y), std::to_string(p.z)}
                ));
            } else {
                showMessage(tr("minihud.message.toggled", {t.getDisplayName(), "§cOFF§r"}));
            }
            return true;
        });
    }
    {
        RendererToggle& t = renderer(Renderer::RANDOM_TICKS_FIXED);
        t.getHotkeyConfig().getKeyBind().setCallback([&t](KeyAction) {
            t.getBooleanConfig().toggleBooleanValue();
            if (t.isRendererEnabled()) {
                OverlayContext const ctx = currentOverlayContext();
                DVec3 const          p   = ctx.entityPos;
                inst().randomTicksFixed.setNewPos(p);
                std::string const str = "x: " + fmt2(p.x) + ", y: " + fmt2(p.y) + ", z: " + fmt2(p.z);
                showMessage(tr("minihud.message.info.toggled_renderer_on_using_position", {t.getDisplayName(), str}));
            } else {
                showMessage(tr("minihud.message.toggled", {t.getDisplayName(), "§cOFF§r"}));
            }
            return true;
        });
    }
}

bool isBeaconBlock(Block const& b) { return b.getTypeName() == "minecraft:beacon"; }
bool isConduitBlock(Block const& b) { return b.getTypeName() == "minecraft:conduit"; }
bool isLightningRodBlock(Block const& b) { return b.getTypeName().ends_with("lightning_rod"); }

void onBlockChanged(BlockSource& region, BPos const& pos, Block const& previous, Block const& now) {
    if (!region.getLevel().isClientSide()) return; // only the client world is rendered
    Instances&           i   = inst();
    int const            cx  = pos.x >> 4, cz = pos.z >> 4;
    OverlayContext const ctx = currentOverlayContext();
    auto within = [&](int r) {
        return std::abs(ctx.entityBlockPos.x - pos.x) <= r && std::abs(ctx.entityBlockPos.y - pos.y) <= r
            && std::abs(ctx.entityBlockPos.z - pos.z) <= r;
    };

    // OverlayRendererLightLevel.setNeedsUpdate() on nearby block changes
    if (minihud::isEnabled(Renderer::LIGHT_LEVEL) && within(config::Generic::LIGHT_LEVEL_RANGE.getIntegerValue() + 1)) {
        i.lightLevel.setNeedsUpdate();
    }
    if (minihud::isEnabled(Renderer::BLOCK_GRID)
        && config::Generic::BLOCK_GRID_OVERLAY_MODE.getValue<BlockGridMode>() != BlockGridMode::ALL
        && within(config::Generic::BLOCK_GRID_OVERLAY_RADIUS.getIntegerValue() + 1)) {
        i.blockGrid.setNeedsUpdate();
    }
    int const debugRange = config::Generic::DEBUG_RENDERER_RADIUS.getIntegerValue() + 1;
    if (within(debugRange)) {
        if (minihud::isEnabled(Renderer::DEBUG_BLOCK_COLLISION_BOXES)) i.debugCollision.setNeedsUpdate();
        if (minihud::isEnabled(Renderer::DEBUG_BLOCK_SOLID_FACES)) i.debugSolidFaces.setNeedsUpdate();
        if (minihud::isEnabled(Renderer::DEBUG_WATER)) i.debugWater.setNeedsUpdate();
        if (minihud::isEnabled(Renderer::DEBUG_LAVA)) i.debugLava.setNeedsUpdate();
        if (minihud::isEnabled(Renderer::DEBUG_BLOCK_LIGHT)) i.debugBlockLight.setNeedsUpdate();
        if (minihud::isEnabled(Renderer::DEBUG_SKY_LIGHT)) i.debugSkyLight.setNeedsUpdate();
    }
    if (minihud::isEnabled(Renderer::DEBUG_HEIGHT_MAP) && std::abs(ctx.entityBlockPos.x - pos.x) <= debugRange
        && std::abs(ctx.entityBlockPos.z - pos.z) <= debugRange) {
        i.debugHeightMap.setNeedsUpdate();
    }
    i.spawnableColumnHeights.markChunkChanged(cx, cz);
    i.beaconRange.checkNeedsUpdate(pos, isBeaconBlock(previous) || isBeaconBlock(now));
    i.lightningRodRange.onBlockChanged(pos, isLightningRodBlock(previous) || isLightningRodBlock(now));
    if (isConduitBlock(previous) || isConduitBlock(now)) i.conduitRange.setNeedsUpdate();
    data::PositionData::get().onBlockChanged(cx, cz);
}

} // namespace

OverlayRendererBlockGrid&              blockGrid() { return inst().blockGrid; }
OverlayRendererBeaconRange&            beaconRange() { return inst().beaconRange; }
OverlayRendererLightLevel&             lightLevel() { return inst().lightLevel; }
OverlayRendererRandomTickableChunks&   randomTicksFixed() { return inst().randomTicksFixed; }
OverlayRendererRandomTickableChunks&   randomTicksPlayer() { return inst().randomTicksPlayer; }
OverlayRendererRegion&                 regionFiles() { return inst().regionFiles; }
OverlayRendererSlimeChunks&            slimeChunks() { return inst().slimeChunks; }
OverlayRendererSpawnableChunks&        spawnableChunksFixed() { return inst().spawnableChunksFixed; }
OverlayRendererSpawnableChunks&        spawnableChunksPlayer() { return inst().spawnableChunksPlayer; }
OverlayRendererSpawnableColumnHeights& spawnableColumnHeights() { return inst().spawnableColumnHeights; }
OverlayRendererSpawnerPositions&       spawnerPositions() { return inst().spawnerPositions; }
OverlayRendererStructures&             structures() { return inst().structures; }
OverlayRendererWaterFalls&             waterFalls() { return inst().waterFalls; }
OverlayRendererBiomeBorders&           biomeBorders() { return inst().biomeBorders; }
OverlayRendererConduitRange&           conduitRange() { return inst().conduitRange; }
OverlayRendererLightningRodRange&      lightningRodRange() { return inst().lightningRodRange; }
OverlayRendererVillagerInfo&           villagerInfo() { return inst().villagerInfo; }
OverlayRendererVillages&               villages() { return inst().villages; }

BaseOverlayRenderer* forToggle(Renderer toggle) {
    Instances& i = inst();
    switch (toggle) {
    case Renderer::BEACON_RANGE: return &i.beaconRange;
    case Renderer::BLOCK_GRID: return &i.blockGrid;
    case Renderer::LIGHT_LEVEL: return &i.lightLevel;
    case Renderer::RANDOM_TICKS_FIXED: return &i.randomTicksFixed;
    case Renderer::RANDOM_TICKS_PLAYER: return &i.randomTicksPlayer;
    case Renderer::REGION_FILE: return &i.regionFiles;
    case Renderer::SLIME_CHUNKS: return &i.slimeChunks;
    case Renderer::SPAWNABLE_CHUNKS_FIXED: return &i.spawnableChunksFixed;
    case Renderer::SPAWNABLE_CHUNKS_PLAYER: return &i.spawnableChunksPlayer;
    case Renderer::SPAWNABLE_COLUMN_HEIGHTS: return &i.spawnableColumnHeights;
    case Renderer::SPAWNER_POSITIONS: return &i.spawnerPositions;
    case Renderer::STRUCTURE_BOUNDING_BOXES: return &i.structures;
    case Renderer::WATER_FALLS: return &i.waterFalls;
    case Renderer::BIOME_BORDER: return &i.biomeBorders;
    case Renderer::CONDUIT_RANGE: return &i.conduitRange;
    case Renderer::LIGHTNING_ROD_RANGE: return &i.lightningRodRange;
    case Renderer::VILLAGER_INFO: return &i.villagerInfo;
    case Renderer::VILLAGES: return &i.villages;
    case Renderer::DEBUG_BLOCK_COLLISION_BOXES: return &i.debugCollision;
    case Renderer::DEBUG_BLOCK_SOLID_FACES: return &i.debugSolidFaces;
    case Renderer::DEBUG_HEIGHT_MAP: return &i.debugHeightMap;
    case Renderer::DEBUG_WATER: return &i.debugWater;
    case Renderer::DEBUG_CHUNK_BORDER: return &i.debugChunkBorder;
    case Renderer::DEBUG_LAVA: return &i.debugLava;
    case Renderer::DEBUG_BLOCK_LIGHT: return &i.debugBlockLight;
    case Renderer::DEBUG_SKY_LIGHT: return &i.debugSkyLight;
    default: return nullptr;
    }
}

void registerAll() {
    Instances& i = inst();
    if (!gRegistered) {
        gRegistered = true;
        for (auto* r : i.all()) WorldRenderer::get().addRenderer(r);

        // OverlayRenderer.renderBeaconBoxForPlayerIfHoldingItem() and the
        // position text plates are rebuilt each frame.
        WorldRenderer::get().addImmediateDrawer([](DVec3 const& cam, OverlayContext const& ctx, VertexBuilder& quads, VertexBuilder& lines) {
            OverlayRendererBeaconRange::renderHeldBeaconPreview(cam, ctx, quads, lines);
            inst().spawnerPositions.renderPositionText(cam, ctx, quads);
            inst().waterFalls.renderPositionText(cam, ctx, quads);
            renderEntityDebug(cam, ctx, quads, lines);
            renderVillagerLinks(cam, ctx, quads, lines);
        });

        addPlateProducer([](std::vector<TextPlate>& out) {
            inst().villagerInfo.producePlates(out);
            inst().villages.producePlates(out);
        });

        // MiniHudOverlayRenderer.onEnabled() for every renderer toggle
        for (std::size_t t = 0; t < static_cast<std::size_t>(Renderer::COUNT); ++t) {
            auto const type = static_cast<Renderer>(t);
            renderer(type).getBooleanConfig().addEnableListener([type] {
                if (auto* r = forToggle(type)) r->onEnabled();
            });
        }
        for (std::size_t s = 0; s < static_cast<std::size_t>(Structure::COUNT); ++s) {
            auto& st = structure(static_cast<Structure>(s));
            st.getBooleanConfig().addEnableListener([] { inst().structures.setNeedsUpdate(); });
            st.getColorMain().addValueChangeListener([] { inst().structures.setNeedsUpdate(); });
            st.getColorComponents().addValueChangeListener([] { inst().structures.setNeedsUpdate(); });
        }
        setupFixedRendererHotkeys();

        // KeyCallbacks: options that change what a renderer builds
        for (config::ConfigOption* opt : std::initializer_list<config::ConfigOption*>{
                 &config::Generic::LIGHT_LEVEL_AUTO_HEIGHT,          &config::Generic::LIGHT_LEVEL_COLLISION_CHECK,
                 &config::Generic::LIGHT_LEVEL_COLORED_NUMBERS,      &config::Generic::LIGHT_LEVEL_MARKER_CONDITION,
                 &config::Generic::LIGHT_LEVEL_MARKER_MODE,          &config::Generic::LIGHT_LEVEL_MARKER_SIZE,
                 &config::Generic::LIGHT_LEVEL_NUMBER_CONDITION,     &config::Generic::LIGHT_LEVEL_NUMBER_MODE,
                 &config::Generic::LIGHT_LEVEL_NUMBER_OFFSET_BLOCK,  &config::Generic::LIGHT_LEVEL_NUMBER_OFFSET_SKY,
                 &config::Generic::LIGHT_LEVEL_NUMBER_ROTATION,      &config::Generic::LIGHT_LEVEL_RANGE,
                 &config::Generic::LIGHT_LEVEL_SKIP_BLOCK_CHECK,     &config::Generic::LIGHT_LEVEL_THRESHOLD_DIM,
                 &config::Generic::LIGHT_LEVEL_THRESHOLD_SAFE,       &config::Generic::LIGHT_LEVEL_UNDER_WATER,
                 &config::Generic::LIGHT_LEVEL_Z_OFFSET,             &config::Colors::LIGHT_LEVEL_MARKER_BLOCK_LIT,
                 &config::Colors::LIGHT_LEVEL_MARKER_DARK,           &config::Colors::LIGHT_LEVEL_MARKER_DIM,
                 &config::Colors::LIGHT_LEVEL_MARKER_LIT,            &config::Colors::LIGHT_LEVEL_NUMBER_BLOCK_DARK,
                 &config::Colors::LIGHT_LEVEL_NUMBER_BLOCK_DIM,      &config::Colors::LIGHT_LEVEL_NUMBER_BLOCK_LIT,
                 &config::Colors::LIGHT_LEVEL_NUMBER_SKY_DARK,       &config::Colors::LIGHT_LEVEL_NUMBER_SKY_DIM,
                 &config::Colors::LIGHT_LEVEL_NUMBER_SKY_LIT,
             }) {
            opt->addValueChangeListener([] { inst().lightLevel.setNeedsUpdate(); });
        }
        config::Generic::STRUCTURES_RENDER_OUTLINES.addValueChangeListener([] { inst().structures.setNeedsUpdate(); });
        config::Generic::STRUCTURES_RENDER_OUTLINES_WHITE.addValueChangeListener([] { inst().structures.setNeedsUpdate(); });
        config::Generic::STRUCTURES_SPAWN_AREAS.addValueChangeListener([] { inst().structures.setNeedsUpdate(); });
        config::Colors::HARDCODED_SPAWN_AREA_COLOR.addValueChangeListener([] { inst().structures.setNeedsUpdate(); });

        for (config::ConfigOption* opt : std::initializer_list<config::ConfigOption*>{
                 &config::Generic::BIOME_OVERLAY_FIXED,
                 &config::Generic::BIOME_OVERLAY_RANGE,
                 &config::Generic::BIOME_OVERLAY_RANGE_VERTICAL,
                 &config::Generic::BIOME_OVERLAY_SINGLE_COLOR,
             }) {
            opt->addValueChangeListener([] { inst().biomeBorders.setNeedsUpdate(); });
        }
        for (config::ConfigOption* opt : std::initializer_list<config::ConfigOption*>{
                 &config::Generic::BLOCK_GRID_OVERLAY_MODE,
                 &config::Generic::BLOCK_GRID_OVERLAY_RADIUS,
                 &config::Colors::BLOCK_GRID_OVERLAY_COLOR,
             }) {
            opt->addValueChangeListener([] { inst().blockGrid.setNeedsUpdate(); });
        }
        config::Colors::REGION_OVERLAY_COLOR.addValueChangeListener([] { inst().regionFiles.setNeedsUpdate(); });
        config::Generic::SLIME_CHUNK_OVERLAY_RADIUS.addValueChangeListener([] { inst().slimeChunks.setNeedsUpdate(); });
        config::Colors::SLIME_CHUNKS_OVERLAY_COLOR.addValueChangeListener([] { inst().slimeChunks.setNeedsUpdate(); });
        config::Generic::SLIME_CHUNK_TOP_TO_PLAYER.addValueChangeListener([] { inst().slimeChunks.onEnabled(); });
        config::Generic::RANDOM_TICKS_SIMULATION_DISTANCE.addValueChangeListener([] {
            inst().randomTicksFixed.setNeedsUpdate();
            inst().randomTicksPlayer.setNeedsUpdate();
            inst().spawnableChunksFixed.setNeedsUpdate();
            inst().spawnableChunksPlayer.setNeedsUpdate();
        });
        config::Colors::RANDOM_TICKS_FIXED_OVERLAY_COLOR.addValueChangeListener([] { inst().randomTicksFixed.setNeedsUpdate(); });
        config::Colors::RANDOM_TICKS_PLAYER_OVERLAY_COLOR.addValueChangeListener([] { inst().randomTicksPlayer.setNeedsUpdate(); });
        config::Colors::SPAWNABLE_CHUNKS_FIXED.addValueChangeListener([] { inst().spawnableChunksFixed.setNeedsUpdate(); });
        config::Colors::SPAWNABLE_CHUNKS_PLAYER.addValueChangeListener([] { inst().spawnableChunksPlayer.setNeedsUpdate(); });
        config::Generic::SPAWNABLE_COLUMNS_OVERLAY_RADIUS.addValueChangeListener([] { inst().spawnableColumnHeights.setNeedsUpdate(); });
        config::Colors::SPAWNABLE_COLUMNS_OVERLAY_COLOR.addValueChangeListener([] { inst().spawnableColumnHeights.setNeedsUpdate(); });
        for (config::ConfigOption* opt : std::initializer_list<config::ConfigOption*>{
                 &config::Generic::BEACON_RANGE_CHECK_PRIMARY_EFFECT,
                 &config::Colors::BEACON_RANGE_LVL1_OVERLAY_COLOR,
                 &config::Colors::BEACON_RANGE_LVL2_OVERLAY_COLOR,
                 &config::Colors::BEACON_RANGE_LVL3_OVERLAY_COLOR,
                 &config::Colors::BEACON_RANGE_LVL4_OVERLAY_COLOR,
             }) {
            opt->addValueChangeListener([] { inst().beaconRange.setNeedsUpdate(); });
        }
        for (config::ConfigOption* opt : std::initializer_list<config::ConfigOption*>{
                 &config::Generic::CONDUIT_RANGE_OVERLAY_RENDER_OUTLINES,
                 &config::Colors::CONDUIT_RANGE_OVERLAY_COLOR,
                 &config::Colors::CONDUIT_RANGE_OUTLINES,
             }) {
            opt->addValueChangeListener([] { inst().conduitRange.setNeedsUpdate(); });
        }
        config::Colors::LIGHTNING_ROD_RANGE_OVERLAY_COLOR.addValueChangeListener([] { inst().lightningRodRange.setNeedsUpdate(); });
        config::Colors::LIGHTNING_ROD_DAMAGE_ZONE_COLOR.addValueChangeListener([] { inst().lightningRodRange.setNeedsUpdate(); });
        config::Colors::SPAWNER_POSITIONS_OVERLAY_COLOR.addValueChangeListener([] { inst().spawnerPositions.setNeedsUpdate(); });
        config::Colors::WATER_FALL_POSITIONS_OVERLAY_COLOR.addValueChangeListener([] { inst().waterFalls.setNeedsUpdate(); });
        for (config::ConfigOption* opt : std::initializer_list<config::ConfigOption*>{
                 &config::Colors::VILLAGE_BOUNDS,
                 &config::Colors::VILLAGE_POI_BED,
                 &config::Colors::VILLAGE_POI_MEETING,
                 &config::Colors::VILLAGE_POI_JOB_SITE,
             }) {
            opt->addValueChangeListener([] { inst().villages.setNeedsUpdate(); });
        }
        config::Generic::DEBUG_RENDERER_RADIUS.addValueChangeListener([] {
            inst().debugCollision.setNeedsUpdate();
            inst().debugSolidFaces.setNeedsUpdate();
            inst().debugHeightMap.setNeedsUpdate();
            inst().debugWater.setNeedsUpdate();
            inst().debugLava.setNeedsUpdate();
            inst().debugBlockLight.setNeedsUpdate();
            inst().debugSkyLight.setNeedsUpdate();
        });
        config::Colors::DEBUG_COLLISION_BOX_COLOR.addValueChangeListener([] { inst().debugCollision.setNeedsUpdate(); });
        config::Colors::DEBUG_SOLID_FACE_COLOR.addValueChangeListener([] { inst().debugSolidFaces.setNeedsUpdate(); });
        config::Colors::DEBUG_HEIGHT_MAP_COLOR.addValueChangeListener([] { inst().debugHeightMap.setNeedsUpdate(); });
        config::Colors::DEBUG_WATER_COLOR.addValueChangeListener([] { inst().debugWater.setNeedsUpdate(); });
        config::Colors::DEBUG_LAVA_COLOR.addValueChangeListener([] { inst().debugLava.setNeedsUpdate(); });

        // The renderer data of each world (RenderContainer.toJson()).
        data::DataStorage::get().registerSection(
            "renderers",
            [] {
                nlohmann::json obj = nlohmann::json::object();
                for (auto* r : inst().all()) {
                    std::string const id = r->saveId();
                    if (!id.empty()) obj[id] = r->toJson();
                }
                return obj;
            },
            [](nlohmann::json const& obj) {
                if (!obj.is_object()) return;
                for (auto* r : inst().all()) {
                    std::string const id = r->saveId();
                    if (!id.empty() && obj.contains(id) && obj[id].is_object()) r->fromJson(obj[id]);
                }
            },
            [] {
                for (auto* r : inst().all()) r->clear();
                data::StructureData::get().clear();
                WorldRenderer::get().releaseMeshes();
            }
        );

        // Villager trades / zombie villager cure timers (integrated server)
        events::onClientTick([] {
            if (!minihud::isEnabled(Renderer::VILLAGER_INFO)) return;
            inst().villagerInfo.onClientTick(currentOverlayContext());
        });

        // Villages (integrated server / server mod)
        events::onClientTick([] { tickVillages(currentOverlayContext()); });

        // Spawner / water fall chunk scanning
        events::onClientTick([] {
            if (!minihud::isEnabled(Renderer::SPAWNER_POSITIONS) && !minihud::isEnabled(Renderer::WATER_FALLS)) return;
            OverlayContext const ctx = currentOverlayContext();
            if (!ctx.player || !ctx.region) return;
            data::PositionData::get().onClientTick(*ctx.region, ctx.dimension, ctx.entityBlockPos, config::Generic::SPAWNER_SCAN_RADIUS.getIntegerValue());
        });
        events::onWorldLeave([] {
            for (auto* r : inst().all()) r->clear();
            data::StructureData::get().clear();
            WorldRenderer::get().releaseMeshes();
        });
    }

    if (!gBlockListener) {
        gBlockListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::BlockChangedEvent>([](ll::event::BlockChangedEvent& e) {
            BlockPos const& p = e.pos();
            onBlockChanged(e.blockSource(), {p.x, p.y, p.z}, e.previousBlock(), e.newBlock());
        });
    }
}

void unregisterAll() {
    if (gBlockListener) {
        ll::event::EventBus::getInstance().removeListener(gBlockListener);
        gBlockListener = nullptr;
    }
}

} // namespace minihud::render::overlays
