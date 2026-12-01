#include "game/Recorder.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/world/ServerLevelTickEvent.h"
#include "ll/api/event/world/SpawnMobEvent.h"
#include "ll/api/service/Bedrock.h"

#include "mc/platform/UUID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorDefinitionIdentifier.h"
#include "mc/world/actor/ai/village/POIInstance.h"
#include "mc/world/actor/ai/village/Village.h"
#include "mc/world/actor/ai/village/VillageManager.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"
#include "mc/world/level/storage/LevelData.h"

#include "game/VillageReader.h"

namespace vv {

namespace {

nlohmann::json posJson(std::optional<BlockPos> const& p) {
    return p ? nlohmann::json::array({p->x, p->y, p->z}) : nlohmann::json();
}

} // namespace

Recorder::Recorder(JsonlSink& sink) : mSink(sink) {}

void Recorder::start() {
    auto& bus = ll::event::EventBus::getInstance();

    mTickListener = bus.emplaceListener<ll::event::ServerLevelTickEvent>([this](ll::event::ServerLevelTickEvent& ev) {
        auto&       level = ev.level();
        std::string name  = level.getLevelData().mLevelName.get();
        if (!mWorld || *mWorld != name) {
            mWorld = name;
            mSink.setWorld(name);
            mClaims.clear();
            mPrimed = false;
        }

        std::unordered_map<int, ::Dimension*> dimensions;
        level.forEachPlayer([&](::Player& player) {
            auto& dim                                     = player.getDimension();
            dimensions[static_cast<int>(dim.getDimensionId())] = &dim;
            return true;
        });

        std::unordered_map<std::int64_t, ClaimRow>    now;
        std::unordered_map<std::int64_t, std::string> villageOf;
        for (auto const& [dimId, dim] : dimensions) {
            auto& manager = dim->mVillageManager;
            if (!manager) continue;
            for (auto const& [uuid, village] : manager->mVillages.get()) {
                if (!village) continue;
                for (auto const& [actorId, slots] : village->mClaimedPOIs.get()) {
                    auto& row = now[actorId.rawID];
                    for (int kind = 0; kind < 3; ++kind) {
                        if (auto poi = slots[kind].lock()) {
                            auto const& p = poi->mPosition.get();
                            row[kind]     = BlockPos{p.x, p.y, p.z};
                        }
                    }
                    villageOf[actorId.rawID] = uuid.asString();
                }
            }
        }

        if (mPrimed) {
            auto tick  = currentTick(level);
            auto write = [&](std::int64_t villager, int kind, std::optional<BlockPos> const& before, std::optional<BlockPos> const& after) {
                char const* what = after ? (before ? "change" : "claim") : "release";
                auto        vit  = villageOf.find(villager);
                mSink.write(
                    "claims",
                    {
                        {"t",        tick                                                            },
                        {"kind",     what                                                            },
                        {"villager", villager                                                        },
                        {"poi",      kind                                                            },
                        {"pos",      posJson(after)                                                  },
                        {"before",   posJson(before)                                                 },
                        {"village",  vit == villageOf.end() ? nlohmann::json() : nlohmann::json(vit->second)},
                }
                );
            };
            for (auto const& [villager, row] : now) {
                auto old = mClaims.find(villager);
                for (int kind = 0; kind < 3; ++kind) {
                    std::optional<BlockPos> before = old == mClaims.end() ? std::nullopt : old->second[kind];
                    if (before != row[kind]) write(villager, kind, before, row[kind]);
                }
            }
            for (auto const& [villager, row] : mClaims) {
                if (now.contains(villager)) continue;
                for (int kind = 0; kind < 3; ++kind) {
                    if (row[kind]) write(villager, kind, row[kind], std::nullopt);
                }
            }
        }
        mClaims = std::move(now);
        mPrimed = true;
    });

    mSpawnListener = bus.emplaceListener<ll::event::SpawnedMobEvent>([this](ll::event::SpawnedMobEvent& ev) {
        auto const& name = ev.identifier().mCanonicalName.get().getString();
        if (!name.ends_with("iron_golem")) return;
        auto        level   = ll::service::getLevel();
        auto const& pos     = ev.pos();
        auto        spawner = ev.spawner();
        mSink.write(
            "golems",
            {
                {"t",           level ? nlohmann::json(currentTick(*level)) : nlohmann::json()},
                {"kind",        "spawn"                                                       },
                {"pos",         nlohmann::json::array({pos.x, pos.y, pos.z})                  },
                {"natural",     ev.naturalSpawn()                                             },
                {"surface",     ev.surface()                                                  },
                {"fromSpawner", ev.fromSpawner()                                              },
                {"spawner",     spawner ? nlohmann::json(spawner->getTypeName()) : nlohmann::json()},
        }
        );
    });
}

void Recorder::stop() {
    auto& bus = ll::event::EventBus::getInstance();
    if (mTickListener) bus.removeListener(mTickListener);
    if (mSpawnListener) bus.removeListener(mSpawnListener);
    mTickListener.reset();
    mSpawnListener.reset();
}

} // namespace vv
