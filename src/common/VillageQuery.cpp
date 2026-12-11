// SPDX-License-Identifier: LGPL-3.0-only
// The villages of a dimension for the village overlay and the villager
// links (common/ServerData.h). Bedrock keeps villages on the server only: the
// bounds, the dwellers and the points of interest (beds, meeting areas such as
// bells, job sites) with the dwellers that claimed them.
#include "common/ServerData.h"

#include <algorithm>
#include <map>
#include <set>

#include "mc/deps/core/string/HashedString.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/platform/UUID.h"
#include "mc/world/actor/ai/village/POIInstance.h"
#include "mc/world/actor/ai/village/POIType.h"
#include "mc/world/actor/ai/village/Village.h"
#include "mc/world/actor/ai/village/VillageManager.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"
#include "mc/world/phys/AABB.h"

namespace minihud::common {

std::vector<VillageRecord> collectVillages(Level& level, int dimension, DVec3 const& center, double range) {
    std::vector<VillageRecord> out;
    auto dim = level.getDimension(dimension).lock();
    if (!dim) return out;
    VillageManager* manager = dim->mVillageManager.get();
    if (!manager) return out;

    for (auto const& [uuid, village] : *manager->mVillages) {
        if (!village) continue;
        AABB const& b = *village->mBounds;
        // horizontal distance from the position to the bounds
        double const dx = std::max({b.min.x - center.x, 0.0, center.x - b.max.x});
        double const dz = std::max({b.min.z - center.z, 0.0, center.z - b.max.z});
        if (dx * dx + dz * dz > range * range) continue;

        VillageRecord v{};
        v.id   = uuid.asString();
        v.minX = b.min.x;
        v.minY = b.min.y;
        v.minZ = b.min.z;
        v.maxX = b.max.x;
        v.maxY = b.max.y;
        v.maxZ = b.max.z;
        auto const& dwellers = *village->mDwellers;
        for (std::size_t i = 0; i < v.dwellers.size() && i < dwellers.size(); ++i) v.dwellers[i] = static_cast<int>(dwellers[i].size());
        v.raid = village->mRaid.get() != nullptr;

        // Every POI once, with the dwellers that claimed it.
        std::map<POIInstance const*, std::size_t> index;
        auto add = [&](std::shared_ptr<POIInstance> const& poi) -> PoiRecord* {
            if (!poi) return nullptr;
            auto [it, added] = index.try_emplace(poi.get(), v.pois.size());
            if (added) {
                BlockPos const& p    = *poi->mPosition;
                int const       type = static_cast<int>(poi->mType);
                if (type < 0 || type > 2) {
                    index.erase(it);
                    return nullptr;
                }
                v.pois.push_back({static_cast<PoiKind>(type), BPos{p.x, p.y, p.z}, static_cast<int>(poi->mOwnerCapacity), poi->mName->getString(), {}});
            }
            return &v.pois[it->second];
        };
        for (auto const& [owner, pois] : *village->mClaimedPOIs) {
            for (auto const& weak : pois) {
                if (PoiRecord* r = add(weak.lock())) r->owners.push_back(owner.rawID);
            }
        }
        for (auto const& stack : *village->mUnclaimedPOIStacks) {
            for (auto const& weak : stack) add(weak.lock());
        }
        out.push_back(std::move(v));
    }
    return out;
}

} // namespace minihud::common
