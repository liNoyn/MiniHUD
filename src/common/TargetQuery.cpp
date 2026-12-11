// SPDX-License-Identifier: LGPL-3.0-only
// The server side values of the MiniHUD 1.21 info lines (see
// common/ServerData.h): read from the server's world.
#include "common/ServerData.h"

#include <algorithm>
#include <variant>

#include "ll/api/service/Bedrock.h"

#include "mc/deps/core/string/HashedString.h"
#include "mc/entity/components_json_legacy/DryingOutTimerComponent.h"
#include "mc/entity/components/TimerComponent.h"
#include "mc/entity/components/WardenSpawnTrackerComponent.h"
#include "mc/world/actor/state/PropertyComponent.h"
#include "mc/world/actor/state/PropertyContainer.h"
#include "mc/world/level/Tick.h"
#include "mc/entity/components_json_legacy/GeneticsComponent.h"
#include "mc/entity/components_json_legacy/HomeComponent.h"
#include "mc/entity/components_json_legacy/TransformationComponent.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/attribute/AttributeInstance.h"
#include "mc/world/attribute/AttributeInstanceConstRef.h"
#include "mc/world/effect/EffectDuration.h"
#include "mc/world/effect/MobEffect.h"
#include "mc/world/effect/MobEffectIds.h"
#include "mc/world/effect/MobEffectInstance.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/block/actor/BeehiveBlockActor.h"
#include "mc/world/level/block/actor/BlockActor.h"
#include "mc/world/level/block/actor/BlockActorType.h"
#include "mc/world/level/block/actor/ComparatorBlockActor.h"
#include "mc/world/level/block/actor/FurnaceBlockActor.h"
#include "mc/world/level/storage/LevelData.h"

namespace minihud::common {

namespace {

// MobEffect::getNameById() isn't exported by the server SDK: the same name
// from the effect registry.
std::string effectName(uint id) {
    auto& effects = MobEffect::mMobEffects();
    if (id >= 39) return {};
    auto const& effect = effects[static_cast<MobEffectIds>(id)];
    return effect ? std::string(*effect->mResourceName) : std::string{};
}

void readBlock(BlockSource& region, BPos const& p, TargetSnapshot& s) {
    BlockActor* actor = region.getBlockEntity(::BlockPos{p.x, p.y, p.z});
    if (!actor) return;
    switch (actor->getType()) {
    case BlockActorType::Comparator: s.comparatorOutput = static_cast<ComparatorBlockActor&>(*actor).mOutput; break;
    case BlockActorType::Furnace:
    case BlockActorType::BlastFurnace:
    case BlockActorType::Smoker: s.furnaceXp = static_cast<int>(static_cast<FurnaceBlockActor&>(*actor).mStoredXP); break;
    case BlockActorType::Beehive: s.beeCount = static_cast<int>(static_cast<BeehiveBlockActor&>(*actor).mOccupants->size()); break;
    default: break;
    }
}

void readEntity(Actor& actor, TargetSnapshot& s) {
    auto& ctx = actor.getEntityContext();
    if (auto t = ctx.tryGetComponent<TransformationComponent>(); t && t->mDelayTicks > 0) s.conversionTicks = t->mDelayTicks;
    if (auto home = ctx.tryGetComponent<HomeComponent>()) {
        ::BlockPos const& hp = home->mHomePos;
        if (hp != ::BlockPos::MIN()) {
            s.homePos    = BPos{hp.x, hp.y, hp.z};
            s.homeRadius = home->mRestrictionRadius;
        }
    }
    for (MobEffectInstance const& e : actor.getAllEffects()) {
        int const ticks = e.mDuration->mValue;
        if (ticks == 0) continue;
        s.effects.push_back({effectName(e.mId), e.mAmplifier, ticks < 0 ? -1 : ticks});
    }
    if (actor.isPlayer()) {
        AttributeInstance const* level = actor.getAttribute(Player::LEVEL()).mPtr;
        AttributeInstance const* xp    = actor.getAttribute(Player::EXPERIENCE()).mPtr;
        if (level && xp) {
            s.targetXpLevel    = static_cast<int>(level->mCurrentValue);
            s.targetXpProgress = xp->mCurrentValue;
        }
    }
    if (auto props = ctx.tryGetComponent<PropertyComponent>()) {
        PropertyContainer const& c = props->mPropertyContainer;
        if (auto v = c.getValueVariant(HashedString::computeHash("minecraft:oxidation_level"))) {
            if (auto const* str = std::get_if<std::string>(&*v)) s.copperLevel = *str;
        }
        if (auto v = c.getValueVariant(HashedString::computeHash("minecraft:is_waxed"))) {
            if (auto const* b = std::get_if<bool>(&*v)) s.copperWaxed = *b ? 1 : 0;
        }
    }
    // minecraft:timer (copper golem oxidation, dolphin drying out on land):
    // mTimeStamp is the tick the time runs out at, mTime its length.
    if (auto timer = ctx.tryGetComponent<TimerComponent>(); timer && !timer->mHasExecuted) {
        auto const now = static_cast<std::int64_t>(actor.getLevel().getCurrentTick().tickID);
        s.timerRemaining = std::max<std::int64_t>(0, static_cast<std::int64_t>(timer->mTimeStamp) - now);
    }
    // minecraft:drying_out_timer (dolphins on land): the ticks left, then
    // negative ticks once it has dried out and takes damage.
    if (auto dry = ctx.tryGetComponent<DryingOutTimerComponent>(); dry && dry->mState != DryingOutTimerComponent::DryingOutState::StoppedDryingOut) {
        s.dryingTicks = dry->mTicksRemainingUntilDryOut;
        s.driedOut    = dry->mState == DryingOutTimerComponent::DryingOutState::ExceededDryingOutTime;
    }
    if (auto genes = ctx.tryGetComponent<GeneticsComponent>(); genes && !genes->mGenes->empty()) {
        s.pandaMain   = genes->mGenes->front().mainAllele;
        s.pandaHidden = genes->mGenes->front().hiddenAllele;
    }
}

} // namespace

TargetSnapshot sampleTarget(Level& level, Actor* player, std::optional<BPos> block, std::int64_t entityId) {
    TargetSnapshot s;
    s.valid    = true;
    s.blockPos = block;
    s.entityId = entityId;

    LevelData const& data = level.getLevelData();
    s.rainTime            = data.mRainTime;
    s.lightningTime       = data.mLightningTime;

    if (player) {
        if (auto tracker = player->getEntityContext().tryGetComponent<WardenSpawnTrackerComponent>()) s.sculkWarningLevel = tracker->mThreatLevel;
        if (block) readBlock(player->getDimensionBlockSource(), *block, s);
    }
    if (entityId != 0) {
        if (Actor* target = level.fetchEntity(ActorUniqueID{entityId}, false)) readEntity(*target, s);
    }
    return s;
}

} // namespace minihud::common
