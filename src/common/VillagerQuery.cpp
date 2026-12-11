// SPDX-License-Identifier: LGPL-3.0-only
// The librarian enchanted book offers and the zombie villager cure times for
// the villager info overlay (sakura-ryoko/minihud's OverlayRendererVillagerInfo,
// LGPL-3.0); see common/ServerData.h.
#include "common/ServerData.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>

#include "mc/deps/core/string/HashedString.h"
#include "mc/entity/components_json_legacy/EconomyTradeableComponent.h"
#include "mc/entity/components_json_legacy/TransformationComponent.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorDataIDs.h"
#include "mc/world/actor/SynchedActorDataEntityWrapper.h"
#include "mc/world/actor/ai/village/POIInstance.h"
#include "mc/world/actor/ai/village/POIType.h"
#include "mc/world/actor/ai/village/Village.h"
#include "mc/world/actor/ai/village/VillageManager.h"
#include "mc/world/item/ItemInstance.h"
#include "mc/world/item/enchanting/Enchant.h"
#include "mc/world/item/enchanting/EnchantmentInstance.h"
#include "mc/world/item/enchanting/ItemEnchants.h"
#include "mc/world/item/trading/MerchantRecipe.h"
#include "mc/world/item/trading/MerchantRecipeList.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"

namespace minihud::common {

namespace {

// The translation key ("enchantment.mending"); the client translates it
// (Java: Enchantment.getFullname()).
std::string enchantName(Enchant const& e) { return *e.mDescription; }

} // namespace

// Server thread: the villagers / zombie villagers around the position.
std::vector<VillagerRecord> collectVillagers(Level& level, int dimension, DVec3 const& center, bool books, bool conversion) {
    std::vector<VillagerRecord> out;
    auto&      enchants   = Enchant::mEnchants();

    // The job sites the villagers claimed, from the villages of the dimension.
    std::map<std::int64_t, BPos> jobSites;
    if (auto dim = level.getDimension(dimension).lock()) {
        if (VillageManager* villages = dim->mVillageManager.get()) {
            for (auto const& [_, village] : *villages->mVillages) {
                if (!village) continue;
                for (auto const& [owner, pois] : *village->mClaimedPOIs) {
                    if (auto poi = pois[static_cast<std::size_t>(POIType::Jobsite)].lock()) {
                        BlockPos const& bp = *poi->mPosition;
                        jobSites[owner.rawID] = {bp.x, bp.y, bp.z};
                    }
                }
            }
        }
    }

    for (Actor* actor : level.getRuntimeActorList()) {
        if (!actor || static_cast<int>(actor->getDimensionId()) != dimension) continue;
        Vec3 const& p = actor->getPosition();
        // Java: the camera entity's box expanded by 30 / 10 / 30
        if (std::abs(p.x - center.x) > 30.5 || std::abs(p.y - center.y) > 11.5 || std::abs(p.z - center.z) > 30.5) continue;
        std::string const& type = actor->getTypeName();
        VillagerRecord     target{actor->getOrCreateUniqueID().rawID, DVec3{p.x, p.y, p.z}, {}, -1};

        if (books && type.find("villager") != std::string::npos && type.find("zombie") == std::string::npos) {
            auto trade = actor->getEntityContext().tryGetComponent<EconomyTradeableComponent>();
            // Only the generated offers (getOffers() would generate them).
            MerchantRecipeList const* offers = trade ? trade->mOffers.get() : nullptr;
            if (!offers) continue;
            // Java clients only get the unlocked offers: the tiers up to the
            // villager's (entity data TradeTier).
            int const tier = actor->mEntityData->getInt(static_cast<ushort>(ActorDataIDs::TradeTier));
            for (MerchantRecipe const& recipe : offers->mRecipeList.get()) {
                if (recipe.mTier > tier) continue;
                ItemInstance const& sell = recipe.mSell;
                if (sell.isNull() || sell.getTypeName() != "minecraft:enchanted_book") continue;
                ItemInstance const& buyA     = recipe.mBuyA;
                int const           emeralds = !buyA.isNull() && buyA.getTypeName() == "minecraft:emerald" ? buyA.mCount : -1;
                for (EnchantmentInstance const& inst : sell.constructItemEnchantsFromUserData().getAllEnchants()) {
                    auto const idx = static_cast<std::size_t>(static_cast<int>(inst.mEnchantType));
                    if (idx >= enchants.size() || !enchants[idx]) continue;
                    Enchant const& e = *enchants[idx];
                    target.books.push_back({static_cast<int>(idx), inst.mLevel, e.getMaxLevel(), e.isTreasureOnly(), enchantName(e), emeralds});
                }
            }
            if (target.books.empty()) continue;
            if (auto it = jobSites.find(target.uniqueId); it != jobSites.end()) target.jobSite = it->second;
            out.push_back(std::move(target));
        } else if (conversion && type.find("zombie_villager") != std::string::npos) {
            auto transform = actor->getEntityContext().tryGetComponent<TransformationComponent>();
            if (!transform || transform->mDelayTicks <= 0) continue;
            target.conversionTicks = transform->mDelayTicks;
            out.push_back(std::move(target));
        }
    }
    return out;
}

// The text lines of a librarian (OverlayRendererVillagerInfo.update()).

} // namespace minihud::common
