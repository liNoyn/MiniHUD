// SPDX-License-Identifier: LGPL-3.0-only
// See TextPlates.h. The layout follows malilib's TextPlateRenderState /
// TextPlateRenderer (sakura-ryoko/malilib, LGPL-3.0): the background spans
// (-maxLineWidth / 2 - 1, -1) .. (maxLineWidth / 2, 9 * lines - 1) font
// pixels, the lines are centered and 9 font pixels apart.
#include "render/TextPlates.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "ll/api/service/Bedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/deps/core/math/Vec3.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/BlockRenderLayer.h"
#include "mc/world/level/block/BlockType.h"
#include "mc/world/phys/HitResult.h"
#include "mc/world/phys/HitResultType.h"
#include "mc/world/level/ShapeType.h"

#include "gui/Gui2d.h"

namespace minihud::render {

namespace {

struct Camera {
    bool      valid = false;
    DVec3     pos;
    glm::mat4 proj{1.f};
    glm::mat4 viewWorld{1.f};
    float     partialTicks = 0.f;
};

std::mutex                 gMutex;
Camera                     gCamera;
std::vector<PlateProducer> gProducers;

// A solid opaque block between the camera and the point (Java: the depth test).
bool blocked(BlockSource const& region, DVec3 const& from, DVec3 const& to) {
    Vec3 const a{static_cast<float>(from.x), static_cast<float>(from.y), static_cast<float>(from.z)};
    Vec3 const b{static_cast<float>(to.x), static_cast<float>(to.y), static_cast<float>(to.z)};
    double const dist = std::sqrt((to.x - from.x) * (to.x - from.x) + (to.y - from.y) * (to.y - from.y) + (to.z - from.z) * (to.z - from.z));
    HitResult const hit = region.clip(
        a,
        b,
        false,
        ShapeType::Outline,
        static_cast<int>(dist) + 2,
        false,
        false,
        nullptr,
        [](BlockSource const&, Block const& block, bool) {
            auto const layer = block.getBlockType().mRenderLayer;
            return layer == BlockRenderLayer::RenderlayerOpaque || layer == BlockRenderLayer::RenderlayerSeasonsOpaque;
        },
        false
    );
    if (hit.mType != HitResultType::Tile) return false;
    // A hit beyond the plate does not hide it.
    Vec3 const& p = hit.mPos;
    double const d = std::sqrt((p.x - from.x) * (p.x - from.x) + (p.y - from.y) * (p.y - from.y) + (p.z - from.z) * (p.z - from.z));
    return d < dist - 0.05;
}

} // namespace

void setPlateCamera(DVec3 const& cameraPos, float const* projection16, float const* viewWorld16, float partialTicks) {
    std::lock_guard lock(gMutex);
    gCamera.valid        = true;
    gCamera.pos          = cameraPos;
    gCamera.proj         = glm::make_mat4(projection16);
    gCamera.viewWorld    = glm::make_mat4(viewWorld16);
    gCamera.partialTicks = partialTicks;
}

float platePartialTicks() {
    std::lock_guard lock(gMutex);
    return gCamera.partialTicks;
}

void addPlateProducer(PlateProducer producer) { gProducers.push_back(std::move(producer)); }

void drawTextPlates(gui::Gui2d& g) {
    Camera cam;
    {
        std::lock_guard lock(gMutex);
        cam = gCamera;
    }
    if (!cam.valid) return;

    std::vector<TextPlate> plates;
    for (auto& producer : gProducers) producer(plates);
    if (plates.empty()) return;

    auto ci = ll::service::getClientInstance();
    LocalPlayer* player = ci ? ci->getLocalPlayer() : nullptr;
    BlockSource const* region = player ? &player->getDimensionBlockSource() : nullptr;

    float const W = g.width(), H = g.height();
    glm::mat4 const mvp = cam.proj * cam.viewWorld;

    struct Placed {
        TextPlate const* plate;
        float            x, y, s, depth;
    };
    std::vector<Placed> placed;
    for (TextPlate const& plate : plates) {
        if (plate.lines.empty()) continue;
        glm::vec4 const rel{
            static_cast<float>(plate.pos.x - cam.pos.x),
            static_cast<float>(plate.pos.y - cam.pos.y),
            static_cast<float>(plate.pos.z - cam.pos.z),
            1.f
        };
        glm::vec4 const clip = mvp * rel;
        if (clip.w <= 0.05f) continue; // behind the camera
        float const x = (clip.x / clip.w * 0.5f + 0.5f) * W;
        float const y = (0.5f - clip.y / clip.w * 0.5f) * H;
        // GUI pixels per font pixel at that distance
        float const s = static_cast<float>(plate.scale) * cam.proj[1][1] * (H * 0.5f) / clip.w;
        if (s < 0.05f || x < -W || x > 2 * W || y < -H || y > 2 * H) continue;
        if (!plate.renderThrough && region) {
            double const midY = plate.pos.y - plate.scale * 4.5 * static_cast<double>(plate.lines.size());
            if (blocked(*region, cam.pos, {plate.pos.x, midY, plate.pos.z})) continue;
        }
        placed.push_back({&plate, x, y, s, clip.w});
    }
    // far ones first
    std::sort(placed.begin(), placed.end(), [](Placed const& a, Placed const& b) { return a.depth > b.depth; });

    for (Placed const& p : placed) {
        TextPlate const& plate = *p.plate;
        float maxWidth = 0;
        std::vector<float> widths;
        for (auto const& line : plate.lines) {
            widths.push_back(g.textWidth(line, 1.f));
            maxWidth = std::max(maxWidth, widths.back());
        }
        float const half   = std::floor(maxWidth / 2.f);
        float const height = gui::Gui2d::fontHeight() * static_cast<float>(plate.lines.size()) - 1.f;
        g.fill(p.x + (-half - 1.f) * p.s, p.y - 1.f * p.s, p.x + half * p.s, p.y + height * p.s, plate.background);
        for (std::size_t i = 0; i < plate.lines.size(); ++i) {
            float const tx = p.x - widths[i] / 2.f * p.s;
            float const ty = p.y + gui::Gui2d::fontHeight() * static_cast<float>(i) * p.s;
            g.text(plate.lines[i], tx, ty, plate.textColor, false, p.s);
        }
        g.flush();
    }
}

} // namespace minihud::render
