// SPDX-License-Identifier: LGPL-3.0-only
// Ports of the MiniHUD 1.21 overlays OverlayRendererBiomeBorders,
// OverlayRendererConduitRange and OverlayRendererLightningRodRange
// (sakura-ryoko/minihud, LGPL-3.0), with the Bedrock rules:
//  - Biome borders: Bedrock stores the biome of every block (3D), read from
//    the client chunks. The edge strips / quad merging are MiniHUD's.
//  - Conduit (ConduitBlockActor tick, checked by disassembly): range =
//    frame blocks / 7 * 16, active from 16 frame blocks, mobs are attacked
//    at 42. Players get Conduit Power when their position (the eyes) is in
//    the box conduit position +- range (inclusive, around the block's
//    corner), not inside a sphere like Java. That box is drawn for the feet.
//  - Lightning rod (checked by disassembly of the chunk tick): a lightning
//    strike looks for rods with BlockSource::fetchBlocksInCylinder(strike
//    position, radius 64, height 64), so in a cylinder of radius 64 that
//    reaches 64 blocks up and down (Java: a POI search of 128 blocks).
//    Of those, the nearest rod at or above the height map
//    where it rains gets the strike.
#include "render/Overlays.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <string_view>
#include <unordered_map>

#include "mc/deps/core/string/HashedString.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/ChunkBlockPos.h"
#include "mc/world/level/biome/Biome.h"
#include "mc/world/level/block/actor/BlockActor.h"
#include "mc/world/level/block/actor/BlockActorType.h"
#include "mc/world/level/block/actor/ConduitBlockActor.h"
#include "mc/world/level/chunk/LevelChunk.h"
#include "mc/world/level/chunk/LevelChunkBlockActorStorage.h"

#include "config/Configs.h"
#include "render/ShapeRenderUtils.h"
#include "render/WorldRenderer.h"
#include "render/WorldAccess.h"
#include "shape/Shapes.h"

namespace minihud::render {

namespace {

std::int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// ================================================================ biome borders

std::int64_t subChunkKey(int cx, int cy, int cz) {
    return (static_cast<std::int64_t>(cx) & 0x3FFFFF) | ((static_cast<std::int64_t>(cz) & 0x3FFFFF) << 22)
         | ((static_cast<std::int64_t>(cy) & 0xFFFFF) << 44);
}

// MiniHUD's custom biome colors, under the Bedrock biome names (the Java
// name is in the comment where it differs).
std::unordered_map<std::string_view, std::uint32_t> const& biomeColorTable() {
    static std::unordered_map<std::string_view, std::uint32_t> const table{
        {"bamboo_jungle", 0x50FF10},
        {"bamboo_jungle_hills", 0x50FF10},
        {"basalt_deltas", 0x888888},
        {"beach", 0xF2EFC2},
        {"birch_forest", 0x45D69B},
        {"birch_forest_hills", 0x45D69B},
        {"birch_forest_mutated", 0x56A45D},       // old_growth_birch_forest
        {"birch_forest_hills_mutated", 0x7CE985}, // tall_birch_hills
        {"cherry_grove", 0xEFBAF1},
        {"cold_beach", 0xE0DD95}, // snowy_beach
        {"cold_ocean", 0x0709EB},
        {"cold_taiga", 0xC9EFC5},         // snowy_taiga
        {"cold_taiga_hills", 0x4FB043},   // snowy_taiga_hills
        {"cold_taiga_mutated", 0xA1BBE9}, // snowy_taiga_mountains
        {"crimson_forest", 0xFF0713},
        {"dappled_forest", 0xF23E17},
        {"deep_cold_ocean", 0x261FB4},
        {"deep_dark", 0x1F2E35},
        {"deep_frozen_ocean", 0x1F69B4},
        {"deep_lukewarm_ocean", 0x1FB3B4},
        {"deep_ocean", 0x1D41E4},
        {"deep_warm_ocean", 0x1DC5E4},
        {"desert", 0xF2EE01},
        {"desert_hills", 0xF2B801},
        {"desert_mutated", 0xC0F201}, // desert_lakes
        {"dripstone_caves", 0xB29268},
        {"extreme_hills", 0xC5C5C5},                    // windswept_hills
        {"extreme_hills_edge", 0x818181},               // mountain_edge
        {"extreme_hills_mutated", 0x939088},            // windswept_gravelly_hills
        {"extreme_hills_plus_trees", 0x97B994},         // windswept_forest
        {"extreme_hills_plus_trees_mutated", 0x678FA4}, // modified_gravelly_mountains
        {"flower_forest", 0x71E78B},
        {"forest", 0x21A13D},
        {"forest_hills", 0x3BAC30}, // wooded_hills
        {"frozen_ocean", 0x79C7EC},
        {"legacy_frozen_ocean", 0x79C7EC},
        {"frozen_peaks", 0x5F9BA9},
        {"frozen_river", 0xBDDEED},
        {"grove", 0x88B8AA},
        {"hell", 0xA95355},              // nether_wastes
        {"ice_mountains", 0xDDDDDD},     // snowy_mountains
        {"ice_plains", 0xE6F4F7},        // snowy_plains
        {"ice_plains_spikes", 0x24FBFF}, // ice_spikes
        {"jagged_peaks", 0x6E8286},
        {"jungle", 0x72EF5D},
        {"jungle_edge", 0x3DE296},         // sparse_jungle
        {"jungle_edge_mutated", 0x69BC23}, // modified_jungle_edge
        {"jungle_hills", 0x26AD6F},
        {"jungle_mutated", 0x9FE961}, // modified_jungle
        {"lukewarm_ocean", 0x22D9E6},
        {"lush_caves", 0x4ACE47},
        {"mangrove_swamp", 0x313D1F},
        {"meadow", 0x4F7B48},
        {"mega_taiga", 0xC29E45},                  // old_growth_pine_taiga
        {"mega_taiga_hills", 0xBBAA7F},            // giant_tree_taiga_hills
        {"mesa", 0xFFC040},                        // badlands
        {"mesa_bryce", 0xE278A9},                  // eroded_badlands
        {"mesa_plateau", 0xFFC040},                // badlands_plateau
        {"mesa_plateau_mutated", 0x7F7B21},        // modified_badlands_plateau
        {"mesa_plateau_stone", 0xCBAA3D},          // wooded_badlands
        {"mesa_plateau_stone_mutated", 0xBCB623},  // modified_wooded_badlands_plateau
        {"mushroom_island", 0xE625EA},             // mushroom_fields
        {"mushroom_island_shore", 0xEC7F5E},       // mushroom_field_shore
        {"ocean", 0x0926ED},
        {"pale_garden", 0x747668},
        {"plains", 0x1EA128},
        {"redwood_taiga_hills_mutated", 0xB74615}, // giant_spruce_taiga_hills
        {"redwood_taiga_mutated", 0xCB710B},       // old_growth_spruce_taiga
        {"river", 0x2D6EDA},
        {"roofed_forest", 0x009301},         // dark_forest
        {"roofed_forest_mutated", 0x6DA77C}, // dark_forest_hills
        {"savanna", 0xBEBB61},
        {"savanna_mutated", 0xEBB433}, // windswept_savanna
        {"savanna_plateau", 0xEBE433},
        {"savanna_plateau_mutated", 0xB19D6F}, // shattered_savanna_plateau
        {"snowy_slopes", 0xB0C3CD},
        {"soulsand_valley", 0x694935},
        {"stone_beach", 0xABABAB}, // stony_shore
        {"stony_peaks", 0x7C7C7C},
        {"sulfur_caves", 0xC9B967},
        {"sunflower_plains", 0x93DF19},
        {"swampland", 0x27960B},         // swamp
        {"swampland_mutated", 0x89D267}, // swamp_hills
        {"taiga", 0x026900},
        {"taiga_hills", 0x405C3F},
        {"taiga_mutated", 0x759875}, // taiga_mountains
        {"the_end", 0xC7E030},
        {"warm_ocean", 0x189EF4},
        {"warped_forest", 0x2797A0},
    };
    return table;
}

// getColorFromHue(): fully saturated color for the hue.
std::uint32_t colorFromHue(int hue) {
    float const h = static_cast<float>(hue % 360) / 60.f;
    float const x = 1.f - std::abs(std::fmod(h, 2.f) - 1.f);
    float       r = 0, g = 0, b = 0;
    switch (static_cast<int>(h)) {
    case 0: r = 1, g = x; break;
    case 1: r = x, g = 1; break;
    case 2: g = 1, b = x; break;
    case 3: g = x, b = 1; break;
    case 4: r = x, b = 1; break;
    default: r = 1, b = x; break;
    }
    auto byte = [](float v) { return static_cast<std::uint32_t>(v * 255.f + 0.5f); };
    return (byte(r) << 16) | (byte(g) << 8) | byte(b);
}

// Biome::mId (BiomeIdType is a 16 bit id).
int biomeIdOf(Biome const& b) { return *reinterpret_cast<std::uint16_t const*>(&b.mId); }

// Biome id -> color, filled as biomes are seen.
std::unordered_map<int, Color4f>& biomeColors() {
    static std::unordered_map<int, Color4f> colors;
    return colors;
}

void registerBiomeColor(Biome const& biome) {
    int const id = biomeIdOf(biome);
    auto&     colors = biomeColors();
    if (colors.contains(id)) return;
    std::string name = biome.mHash->getString();
    if (auto p = name.find(':'); p != std::string::npos) name = name.substr(p + 1);
    auto const&   table = biomeColorTable();
    auto const    it    = table.find(name);
    // Java spreads the hues over the registry size; Bedrock ids are small
    // integers, so spread them with a fixed step instead.
    std::uint32_t const rgb = it != table.end() ? it->second : colorFromHue(id * 47);
    colors[id]              = Color4f::fromColor(0xFF000000u | rgb).withAlpha(0.25f);
}

Color4f biomeColor(int id) {
    static Color4f const fixed = Color4f::fromColor(0xFF30F030).withAlpha(0.25f);
    if (config::Generic::BIOME_OVERLAY_SINGLE_COLOR.getBooleanValue()) return fixed;
    auto const& colors = biomeColors();
    auto const  it     = colors.find(id);
    return it != colors.end() ? it->second : fixed;
}

struct EdgeStrip {
    int       x, y, z;
    Direction side;
    int       length;
    int       biomeId;
};

using BiomeGrid = std::array<Biome const*, 18 * 18 * 18>;
inline Biome const* at(BiomeGrid const& g, int x, int y, int z) { return g[(x * 18 + y) * 18 + z]; }

class StripBuilder {
public:
    StripBuilder(int minX, int minY, int minZ, BiomeGrid const& biomes) : mMinX(minX), mMinY(minY), mMinZ(minZ), mBiomes(biomes) {
        mStrips.assign(16 * 16 * 16 * 6, -1);
    }

    // buildQuadsFromBiomeData()
    void build(std::vector<OverlayRendererBiomeBorders::Quad>& out) {
        static constexpr Direction kXSides[] = {Direction::NORTH, Direction::SOUTH, Direction::DOWN, Direction::UP};
        static constexpr Direction kZSides[] = {Direction::WEST, Direction::EAST};
        for (int y = 1; y < 17; ++y) {
            for (int z = 1; z < 17; ++z) {
                mStartPos.fill(-1);
                Biome const* last = nullptr;
                for (int x = 1; x < 17; ++x) {
                    Biome const* biome = at(mBiomes, x, y, z);
                    buildStrips(x, y, z, Axis::X, biome, last, kXSides);
                    last = biome;
                }
                endStrips(17, y, z, Axis::X, last, kXSides);
            }
        }
        for (int y = 1; y < 17; ++y) {
            for (int x = 1; x < 17; ++x) {
                mStartPos.fill(-1);
                Biome const* last = nullptr;
                for (int z = 1; z < 17; ++z) {
                    Biome const* biome = at(mBiomes, x, y, z);
                    buildStrips(x, y, z, Axis::Z, biome, last, kZSides);
                    last = biome;
                }
                endStrips(x, y, 17, Axis::Z, last, kZSides);
            }
        }
        toQuads(out);
    }

private:
    static int idOf(Biome const* b) { return b ? biomeIdOf(*b) : -1; }
    int&       stripAt(int x, int y, int z, int side) { return mStrips[(((x & 15) * 16 + (y & 15)) * 16 + (z & 15)) * 6 + side]; }

    void addStrip(int sx, int sy, int sz, Direction side, int length, int biomeId) {
        stripAt(sx, sy, sz, static_cast<int>(side)) = static_cast<int>(mList.size());
        mList.push_back({sx, sy, sz, side, length, biomeId});
    }

    template <std::size_t N>
    void buildStrips(int x, int y, int z, Axis axis, Biome const* biome, Biome const* last, Direction const (&sides)[N]) {
        int const pos = axis == Axis::X ? x : z;
        for (Direction side : sides) {
            Biome const* adj        = at(mBiomes, x + xOffset(side), y + yOffset(side), z + zOffset(side));
            int const    sideIndex  = static_cast<int>(side);
            int          stripStart = mStartPos[sideIndex];
            if (stripStart >= 0 && last != nullptr && (biome != last || biome == adj)) {
                int sx = mMinX + x, sy = mMinY + y, sz = mMinZ + z;
                if (axis == Axis::X) sx = mMinX + stripStart;
                else sz = mMinZ + stripStart;
                addStrip(sx, sy, sz, side, pos - stripStart, idOf(last));
                stripStart           = -1;
                mStartPos[sideIndex] = -1;
            }
            if (biome != adj && stripStart < 0) mStartPos[sideIndex] = pos;
        }
    }

    template <std::size_t N>
    void endStrips(int x, int y, int z, Axis axis, Biome const* last, Direction const (&sides)[N]) {
        for (Direction side : sides) {
            int const sideIndex  = static_cast<int>(side);
            int const stripStart = mStartPos[sideIndex];
            if (stripStart < 0) continue;
            int sx = mMinX + x, sy = mMinY + y, sz = mMinZ + z;
            if (axis == Axis::X) sx = mMinX + stripStart;
            else sz = mMinZ + stripStart;
            addStrip(sx, sy, sz, side, 16 - stripStart + 1, idOf(last));
            mStartPos[sideIndex] = -1;
        }
    }

    // buildStripsToQuads(): merge equal strips upwards (or southwards for
    // the horizontal faces).
    void toQuads(std::vector<OverlayRendererBiomeBorders::Quad>& out) {
        std::vector<std::uint8_t> handled(16 * 16 * 16, 0);
        auto                      h = [&](int x, int y, int z) -> std::uint8_t& { return handled[(x * 16 + y) * 16 + z]; };
        for (EdgeStrip const& strip : mList) {
            int const sideIndex = static_cast<int>(strip.side);
            int const x = strip.x & 15, y = strip.y & 15, z = strip.z & 15;
            if (h(x, y, z) & (1 << sideIndex)) continue;
            bool const vertical = axisOf(strip.side) != Axis::Y;
            int const  limit    = 16 - (vertical ? y : z);
            int        count    = 1;
            h(x, y, z) |= static_cast<std::uint8_t>(1 << sideIndex);
            for (int i = 1; i < limit; ++i) {
                int const tx = x, ty = vertical ? y + i : y, tz = vertical ? z : z + i;
                int const next = stripAt(tx, ty, tz, sideIndex);
                if (next < 0) break;
                EdgeStrip const& n = mList[next];
                if (n.length != strip.length || n.biomeId != strip.biomeId) break;
                h(tx, ty, tz) |= static_cast<std::uint8_t>(1 << sideIndex);
                ++count;
            }
            out.push_back({strip.x, strip.y, strip.z, strip.length, count, strip.side, strip.biomeId});
        }
    }

    int                    mMinX, mMinY, mMinZ;
    BiomeGrid const&       mBiomes;
    std::array<int, 6>     mStartPos{};
    std::vector<int>       mStrips;
    std::vector<EdgeStrip> mList;
};

// readBiomesAndFindEdges() for one sub chunk; false if the chunk or one of
// its neighbors isn't loaded.
bool buildSubChunk(BlockSource& world, int cx, int cy, int cz, int minY, int maxY, std::vector<OverlayRendererBiomeBorders::Quad>& out) {
    LevelChunk* chunks[3][3];
    for (int dx = 0; dx < 3; ++dx) {
        for (int dz = 0; dz < 3; ++dz) {
            chunks[dx][dz] = world.getChunk(cx + dx - 1, cz + dz - 1);
            if (!chunks[dx][dz]) return false;
        }
    }
    int const startX = (cx << 4) - 1;
    int const startY = (cy << 4) - 1;
    int const startZ = (cz << 4) - 1;
    auto      biomes = std::make_unique<BiomeGrid>();
    for (int x = 0; x < 18; ++x) {
        for (int z = 0; z < 18; ++z) {
            LevelChunk& chunk = *chunks[(x + 15) / 16][(z + 15) / 16];
            for (int y = 0; y < 18; ++y) {
                int const       wy = std::clamp(startY + y, minY, maxY - 1);
                ::BlockPos const p{startX + x, wy, startZ + z};
                Biome const&    biome = chunk.getBiome(ChunkBlockPos{p, static_cast<short>(minY)});
                registerBiomeColor(biome);
                (*biomes)[(x * 18 + y) * 18 + z] = &biome;
            }
        }
    }
    StripBuilder(startX, startY, startZ, *biomes).build(out);
    return true;
}

// RenderUtils.renderInsetQuad() + renderBiomeBorderFakeLines()
void renderInsetQuad(OverlayRendererBiomeBorders::Quad const& q, double inset, Color4f const& color, DVec3 const& cam, VertexBuilder& quads, VertexBuilder& lines) {
    double const minX = q.x - cam.x, minY = q.y - cam.y, minZ = q.z - cam.z;
    double const w = q.width, h = q.height;
    double       lx0 = minX, ly0 = minY, lz0 = minZ;
    double       lx1 = minX, ly1 = minY, lz1 = minZ;
    DVec3        c[4];

    // Inward-facing quad winding matching Java RenderUtils.renderInsetQuad(),
    // paired with back-face culling so only one side of each border is drawn.
    switch (q.side) {
    case Direction::WEST: {
        double const px = minX + inset;
        c[0] = {px, minY, minZ}, c[1] = {px, minY + h, minZ}, c[2] = {px, minY + h, minZ + w}, c[3] = {px, minY, minZ + w};
        lx0 = lx1 = px, ly1 = minY + h, lz1 = minZ + w;
        break;
    }
    case Direction::EAST: {
        double const px = minX + 1.0 - inset;
        c[0] = {px, minY, minZ}, c[1] = {px, minY, minZ + w}, c[2] = {px, minY + h, minZ + w}, c[3] = {px, minY + h, minZ};
        lx0 = lx1 = px, ly1 = minY + h, lz1 = minZ + w;
        break;
    }
    case Direction::NORTH: {
        double const pz = minZ + inset;
        c[0] = {minX, minY, pz}, c[1] = {minX + w, minY, pz}, c[2] = {minX + w, minY + h, pz}, c[3] = {minX, minY + h, pz};
        lz0 = lz1 = pz, lx1 = minX + w, ly1 = minY + h;
        break;
    }
    case Direction::SOUTH: {
        double const pz = minZ + 1.0 - inset;
        c[0] = {minX, minY, pz}, c[1] = {minX, minY + h, pz}, c[2] = {minX + w, minY + h, pz}, c[3] = {minX + w, minY, pz};
        lz0 = lz1 = pz, lx1 = minX + w, ly1 = minY + h;
        break;
    }
    case Direction::DOWN: {
        double const py = minY + inset;
        c[0] = {minX, py, minZ}, c[1] = {minX, py, minZ + h}, c[2] = {minX + w, py, minZ + h}, c[3] = {minX + w, py, minZ};
        ly0 = ly1 = py, lx1 = minX + w, lz1 = minZ + h;
        break;
    }
    case Direction::UP:
    default: {
        double const py = minY + 1.0 - inset;
        c[0] = {minX, py, minZ}, c[1] = {minX + w, py, minZ}, c[2] = {minX + w, py, minZ + h}, c[3] = {minX, py, minZ + h};
        ly0 = ly1 = py, lx1 = minX + w, lz1 = minZ + h;
        break;
    }
    }

    for (auto const& v : c) quads.posColor(v.x, v.y, v.z, color);

    // Java RenderUtils.renderBiomeBorderFakeLines(): end lines plus 1-block
    // horizontal lines across the height, hiding the 16-block sub-chunk seams.
    Color4f const lineColor = color.withAlpha(1.f);
    auto emitLine = [&](double ax, double ay, double az, double bx, double by, double bz) {
        lines.posColor(ax, ay, az, lineColor);
        lines.posColor(bx, by, bz, lineColor);
    };
    if (axisOf(q.side) == Axis::Y) {
        emitLine(lx0, ly0, lz0, lx0, ly1, lz1);
        emitLine(lx1, ly0, lz0, lx1, ly1, lz1);
        for (int dz = 0; dz <= q.height; ++dz) {
            emitLine(lx0, ly0, lz0 + dz, lx1, ly1, lz0 + dz);
        }
    } else {
        emitLine(lx0, ly0, lz0, lx0, ly1, lz0);
        emitLine(lx1, ly0, lz1, lx1, ly1, lz1);
        for (int dy = 0; dy <= q.height; ++dy) {
            emitLine(lx0, ly0 + dy, lz0, lx1, ly0 + dy, lz1);
        }
    }
}

constexpr int kSubChunksPerUpdate = 32;

} // namespace

bool OverlayRendererBiomeBorders::shouldRender() const { return minihud::isEnabled(Renderer::BIOME_BORDER); }

void OverlayRendererBiomeBorders::onEnabled() {
    mCenter.reset();
    BaseOverlayRenderer::onEnabled();
}

void OverlayRendererBiomeBorders::clear() {
    mQuads.clear();
    mCenter.reset();
    mHasPending = false;
    setNeedsUpdate();
}

bool OverlayRendererBiomeBorders::needsUpdate(OverlayContext const& ctx) {
    if (mNeedsUpdate || ctx.dimension != mDimension) return true;
    // More sub chunks to build: soon. Only unloaded ones left: now and then.
    if (mHasPending && nowMs() - mLastPendingTry > (mPendingBuildable ? 40 : 2000)) return true;
    BPos const& p = ctx.entityBlockPos;
    return std::abs(p.x - mLastUpdatePos.x) > 16 || std::abs(p.y - mLastUpdatePos.y) > 16 || std::abs(p.z - mLastUpdatePos.z) > 16;
}

void OverlayRendererBiomeBorders::update(DVec3 const& cam, OverlayContext const& ctx) {
    if (ctx.dimension != mDimension) {
        mDimension = ctx.dimension;
        mQuads.clear();
        mCenter.reset();
    }
    if (!mCenter || !config::Generic::BIOME_OVERLAY_FIXED.getBooleanValue()) {
        BPos const& p = ctx.entityBlockPos;
        mCenter       = BPos{p.x >> 4, p.y >> 4, p.z >> 4};
    }
    if (mQuads.size() > 32000) mQuads.clear();

    // getSubChunksWithinRange()
    int const range  = std::min(config::Generic::BIOME_OVERLAY_RANGE.getIntegerValue(), ctx.renderDistanceChunks);
    int const rangeV = std::min(config::Generic::BIOME_OVERLAY_RANGE_VERTICAL.getIntegerValue(), ctx.renderDistanceChunks);
    int const minCY  = std::max(ctx.minY >> 4, mCenter->y - rangeV);
    int const maxCY  = std::min((ctx.maxY - 1) >> 4, mCenter->y + rangeV);

    // scheduleTasksForMissingChunks(): Java uses worker threads; here a few
    // sub chunks are built per update, nearest first.
    std::vector<BPos> missing;
    for (int cz = mCenter->z - range; cz <= mCenter->z + range; ++cz) {
        for (int cx = mCenter->x - range; cx <= mCenter->x + range; ++cx) {
            for (int cy = minCY; cy <= maxCY; ++cy) {
                if (!mQuads.contains(subChunkKey(cx, cy, cz))) missing.push_back({cx, cy, cz});
            }
        }
    }
    std::sort(missing.begin(), missing.end(), [&](BPos const& a, BPos const& b) {
        auto d = [&](BPos const& p) { return std::abs(p.x - mCenter->x) + std::abs(p.y - mCenter->y) + std::abs(p.z - mCenter->z); };
        return d(a) < d(b);
    });
    int built         = 0;
    mHasPending       = false;
    mPendingBuildable = false;
    for (BPos const& sc : missing) {
        if (built >= kSubChunksPerUpdate) {
            mHasPending       = true;
            mPendingBuildable = true;
            break;
        }
        std::vector<Quad> quads;
        if (buildSubChunk(*ctx.region, sc.x, sc.y, sc.z, ctx.minY, ctx.maxY, quads)) {
            mQuads[subChunkKey(sc.x, sc.y, sc.z)] = std::move(quads);
            ++built;
        } else {
            mHasPending = true; // not loaded yet: retry later (Java: onChunkLoaded())
        }
    }
    mLastPendingTry = nowMs();

    startBuffers();
    constexpr double inset = 0.0005;
    for (int cz = mCenter->z - range; cz <= mCenter->z + range; ++cz) {
        for (int cx = mCenter->x - range; cx <= mCenter->x + range; ++cx) {
            for (int cy = minCY; cy <= maxCY; ++cy) {
                auto const it = mQuads.find(subChunkKey(cx, cy, cz));
                if (it == mQuads.end()) continue;
                for (Quad const& q : it->second) renderInsetQuad(q, inset, biomeColor(q.biomeId), cam, mQuadBuilder, mLineBuilder);
            }
        }
    }
    uploadBuffers();
}

// ================================================================ conduit range

bool OverlayRendererConduitRange::renderThrough() const { return config::Generic::CONDUIT_RANGE_OVERLAY_RENDER_THROUGH.getBooleanValue(); }

bool OverlayRendererConduitRange::shouldRender() const { return minihud::isEnabled(Renderer::CONDUIT_RANGE); }

bool OverlayRendererConduitRange::needsUpdate(OverlayContext const& ctx) {
    // The conduit's frame and active state change on its tick, so refresh
    // twice a second (Java: updateDistance / block entity updates).
    if (mNeedsUpdate) return true;
    if (nowMs() - mLastUpdate > 500) return true;
    BPos const& p = ctx.entityBlockPos;
    return std::abs(p.x - mLastUpdatePos.x) > 24 || std::abs(p.z - mLastUpdatePos.z) > 24;
}

void OverlayRendererConduitRange::update(DVec3 const& cam, OverlayContext const& ctx) {
    mLastUpdate = nowMs();
    startBuffers();
    Color4f const color    = config::Colors::CONDUIT_RANGE_OVERLAY_COLOR.getColor();
    Color4f const outline  = config::Colors::CONDUIT_RANGE_OUTLINES.getColor();
    bool const    outlines = config::Generic::CONDUIT_RANGE_OVERLAY_RENDER_OUTLINES.getBooleanValue();

    BlockSource& world = *ctx.region;
    int const    r     = ctx.renderDistanceChunks;
    int const    pcx   = ctx.entityBlockPos.x >> 4;
    int const    pcz   = ctx.entityBlockPos.z >> 4;
    for (int cx = pcx - r; cx <= pcx + r; ++cx) {
        for (int cz = pcz - r; cz <= pcz + r; ++cz) {
            LevelChunk* chunk = world.getChunk(cx, cz);
            if (!chunk) continue;
            for (auto const& [cpos, actor] : *chunk->mBlockEntities->mMap) {
                if (!actor || actor->getType() != BlockActorType::Conduit) continue;
                auto const& conduit = static_cast<ConduitBlockActor const&>(*actor);
                int const   range   = conduit.mEffectRange;
                if (!conduit.mIsActive || range <= 0) continue;
                BlockPos const& p    = actor->getPosition();
                // The player's eyes must be in the box; it is drawn for the feet.
                double const    minX = p.x - range - cam.x, minY = p.y - range - 1.62 - cam.y, minZ = p.z - range - cam.z;
                double const    maxX = p.x + range - cam.x, maxY = p.y + range - 1.62 - cam.y, maxZ = p.z + range - cam.z;
                renderBoxSideQuads(minX, minY, minZ, maxX, maxY, maxZ, color, mQuadBuilder);
                if (outlines) renderBoxEdgeLines(minX, minY, minZ, maxX, maxY, maxZ, outline, mLineBuilder);
            }
        }
    }
    uploadBuffers();
}

// ================================================================ lightning rods

namespace {

constexpr int    kAttractionRadius = 64; // Bedrock (Java: 128)
constexpr double kDamageHorizontal = 3;  // MiniHUD's mob damage zone box
constexpr double kDamageMinY       = -2;
constexpr double kDamageMaxY       = 10;

bool isLightningRod(std::string_view name) { return name.ends_with("lightning_rod"); }

// Bedrock: no block with a collision box above the rod.
bool isRodEligible(BlockSource& world, BPos const& rod, int maxY) {
    std::vector<world::Box> boxes;
    for (int y = rod.y + 1; y < maxY; ++y) {
        BPos const p{rod.x, y, rod.z};
        if (world::isAir(world, p)) continue;
        boxes.clear();
        world::collisionBoxes(world, p, boxes);
        if (!boxes.empty()) return false;
    }
    return true;
}

} // namespace

bool OverlayRendererLightningRodRange::shouldRender() const {
    // Lightning only occurs in the Overworld
    return minihud::isEnabled(Renderer::LIGHTNING_ROD_RANGE) && currentOverlayContext().dimension == 0;
}

void OverlayRendererLightningRodRange::clear() {
    mRods.clear();
    mEligible.clear();
    mRescan = true;
    setNeedsUpdate();
}

void OverlayRendererLightningRodRange::onBlockChanged(BPos const& pos, bool isRod) {
    if (!minihud::isEnabled(Renderer::LIGHTNING_ROD_RANGE)) return;
    // A placed / removed rod, or a block placed / removed above a rod.
    if (isRod) mRescan = true;
    for (BPos const& rod : mRods) {
        if (rod.x == pos.x && rod.z == pos.z && pos.y >= rod.y) {
            mRescan = true;
            break;
        }
    }
    if (mRescan) setNeedsUpdate();
}

bool OverlayRendererLightningRodRange::needsUpdate(OverlayContext const& ctx) {
    if (mNeedsUpdate) return true;
    BPos const& p = ctx.entityBlockPos;
    // New chunks come into view as the player moves.
    if (std::abs(p.x - mScanCenter.x) > 32 || std::abs(p.z - mScanCenter.z) > 32) {
        mRescan = true;
        return true;
    }
    return false;
}

void OverlayRendererLightningRodRange::update(DVec3 const& cam, OverlayContext const& ctx) {
    BlockSource& world = *ctx.region;
    if (mRescan) {
        mRescan     = false;
        mScanCenter = ctx.entityBlockPos;
        mRods.clear();
        mEligible.clear();
        // Java: the top block of each column in the chunks within
        // min(render distance, 8). The rod (if it is the topmost collision
        // block) is at or above the light height map, and at or below the
        // rain height (the top block that stops precipitation).
        int const radius = std::min(ctx.renderDistanceChunks, 8);
        int const pcx    = ctx.entityBlockPos.x >> 4;
        int const pcz    = ctx.entityBlockPos.z >> 4;
        for (int cx = pcx - radius; cx <= pcx + radius; ++cx) {
            for (int cz = pcz - radius; cz <= pcz + radius; ++cz) {
                LevelChunk* chunk = world.getChunk(cx, cz);
                if (!chunk) continue;
                // Highest non-air block of the chunk (stored relative to the
                // dimension's min height). Rods aren't light blocking, so an
                // exposed rod is between the light height map and this.
                int const top = std::min(ctx.maxY - 1, static_cast<int>(chunk->mNonAirMaxHeight->mVal) + ctx.minY + 1);
                for (int lx = 0; lx < 16; ++lx) {
                    for (int lz = 0; lz < 16; ++lz) {
                        int const x     = (cx << 4) + lx;
                        int const z     = (cz << 4) + lz;
                        int const light = world::heightValue(world, x, z);
                        int const yMin  = std::max(ctx.minY, light - 1);
                        int const yMax  = top;
                        for (int y = yMax; y >= yMin; --y) {
                            BPos const p{x, y, z};
                            if (world::isAir(world, p)) continue;
                            if (isLightningRod(world::blockName(world, p))) {
                                mRods.insert(p);
                                if (isRodEligible(world, p, ctx.maxY)) mEligible.insert(p);
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    startBuffers();
    Color4f const attraction = config::Colors::LIGHTNING_ROD_RANGE_OVERLAY_COLOR.getColor();
    Color4f const damage     = config::Colors::LIGHTNING_ROD_DAMAGE_ZONE_COLOR.getColor();
    for (BPos const& rod : mEligible) {
        // The strike positions that pick this rod: a cylinder of radius 64
        // around it, 64 blocks up and down.
        shape::ShapeCircle cylinder;
        cylinder.setColor(attraction);
        cylinder.setRadius(kAttractionRadius);
        cylinder.setMainAxis(Direction::UP);
        cylinder.setHeight(kAttractionRadius * 2 + 1);
        cylinder.setCenter(DVec3{rod.x + 0.5, rod.y - kAttractionRadius + 0.5, rod.z + 0.5});
        cylinder.update(cam, ctx);
        mQuadBuilder.append(cylinder.quads());
        mLineBuilder.append(cylinder.lines());

        double const x = rod.x + 0.5 - cam.x, y = rod.y - cam.y, z = rod.z + 0.5 - cam.z;
        double const minX = x - kDamageHorizontal, minY = y + kDamageMinY, minZ = z - kDamageHorizontal;
        double const maxX = x + kDamageHorizontal, maxY = y + kDamageMaxY, maxZ = z + kDamageHorizontal;
        renderBoxSideQuads(minX, minY, minZ, maxX, maxY, maxZ, damage, mQuadBuilder);
        renderBoxEdgeLines(minX, minY, minZ, maxX, maxY, maxZ, damage.withAlpha(1.f), mLineBuilder);
    }
    uploadBuffers();
}

} // namespace minihud::render
