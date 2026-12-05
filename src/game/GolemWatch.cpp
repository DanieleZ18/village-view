#include "game/GolemWatch.h"

#include <cmath>
#include <utility>

#include "ll/api/event/EventBus.h"
#include "ll/api/event/world/ServerLevelTickEvent.h"
#include "ll/api/event/world/SpawnMobEvent.h"

#include "mc/deps/core/math/Vec3.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/Mob.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"
#include "mc/world/level/storage/LevelData.h"
#include "mc/world/phys/AABB.h"

#include "game/VillageReader.h"

namespace vv {

namespace {

constexpr char const* kGolem = "minecraft:iron_golem";
constexpr char const* kCat   = "minecraft:cat";

bool watched(std::string const& type) { return type == kGolem || type == kCat; }

int chunkOf(double v) { return static_cast<int>(std::floor(v / 16.0)); }

} // namespace

void GolemWatch::start() {
    auto& bus      = ll::event::EventBus::getInstance();
    mTickListener  = bus.emplaceListener<ll::event::ServerLevelTickEvent>([this](ll::event::ServerLevelTickEvent& ev) {
        onTick(ev.level());
    });
    mSpawnListener = bus.emplaceListener<ll::event::SpawnedMobEvent>([this](ll::event::SpawnedMobEvent& ev) {
        auto mob = ev.mob();
        if (!mob) return;
        auto const& type = mob->getTypeName();
        if (!watched(type) || !mTracker.remember(mob->getOrCreateUniqueID().rawID)) return;
        auto const& p = ev.pos();
        report(*mob, type, {p.x, p.y, p.z}, true);
    });
}

void GolemWatch::stop() {
    auto& bus = ll::event::EventBus::getInstance();
    if (mTickListener) bus.removeListener(mTickListener);
    if (mSpawnListener) bus.removeListener(mSpawnListener);
    mTickListener.reset();
    mSpawnListener.reset();
}

void GolemWatch::restart() {
    mLevel = nullptr;
    mWorld.clear();
    mTracker.reset();
}

void GolemWatch::report(::Actor& actor, std::string const& type, Vec3 const& feet, bool fromEvent) {
    for (auto const& cb : mCallbacks) cb(actor, type, feet, fromEvent);
}

void GolemWatch::onTick(::Level& level) {
    std::string name = level.getLevelData().mLevelName.get();
    if (mLevel != &level || mWorld != name) {
        mLevel = &level;
        mWorld = name;
        mTracker.reset();
    }
    mTracker.startTick(currentTick(level));

    struct Area {
        ::BlockSource* region;
        int            dimension;
        ::Vec3         feet;
    };
    std::vector<Area> areas;
    level.forEachPlayer([&](::Player& player) {
        auto& dim = player.getDimension();
        areas.push_back({&dim.getBlockSourceFromMainChunkSource(), static_cast<int>(dim.getDimensionId()), player.getFeetPos()});
        return true;
    });

    // Every loaded chunk around every player first, then what is in them.
    for (auto const& a : areas) {
        int y = static_cast<int>(std::floor(a.feet.y));
        for (int cx = chunkOf(a.feet.x - kHorizontal); cx <= chunkOf(a.feet.x + kHorizontal); ++cx) {
            for (int cz = chunkOf(a.feet.z - kHorizontal); cz <= chunkOf(a.feet.z + kHorizontal); ++cz) {
                if (a.region->hasChunksAt(::BlockPos{cx * 16, y, cz * 16}, 0, false)) {
                    mTracker.watch(AppearanceTracker::chunkKey(a.dimension, cx, cz));
                }
            }
        }
    }
    std::vector<std::pair<::Actor*, Vec3>> fresh;
    for (auto const& a : areas) {
        ::AABB box{
            ::Vec3{a.feet.x - kHorizontal, a.feet.y - kVertical, a.feet.z - kHorizontal},
            ::Vec3{a.feet.x + kHorizontal, a.feet.y + kVertical, a.feet.z + kHorizontal}
        };
        for (auto* actor : a.region->getEntities(box, 0.0f)) {
            if (!actor || !actor->isAlive() || !watched(actor->getTypeName())) continue;
            auto f = actor->getFeetPos();
            if (mTracker.firstSight(actor->getOrCreateUniqueID().rawID, AppearanceTracker::chunkKey(a.dimension, chunkOf(f.x), chunkOf(f.z)))) {
                fresh.emplace_back(actor, Vec3{f.x, f.y, f.z});
            }
        }
    }
    mTracker.finishTick();
    for (auto const& [actor, feet] : fresh) report(*actor, actor->getTypeName(), feet, false);
}

} // namespace vv
