#include "game/Recorder.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/world/ServerLevelTickEvent.h"
#include "ll/api/service/Bedrock.h"

#include "mc/platform/UUID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorDefinitionIdentifier.h"
#include "mc/world/actor/ai/village/POIInstance.h"
#include "mc/world/actor/ai/village/Village.h"
#include "mc/world/actor/ai/village/VillageManager.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"
#include "mc/world/level/storage/LevelData.h"

#include "mc/legacy/ActorUniqueID.h"

#include "core/VillageChanges.h"
#include "core/VillageFormula.h"
#include "game/VillageReader.h"

namespace vv {

namespace {

nlohmann::json posJson(std::optional<BlockPos> const& p) {
    return p ? nlohmann::json::array({p->x, p->y, p->z}) : nlohmann::json();
}

} // namespace

Recorder::Recorder(JsonlSink& sink, std::function<void()> onClaimsChanged)
: mSink(sink),
  mOnClaimsChanged(std::move(onClaimsChanged)) {}

void Recorder::start() {
    auto& bus = ll::event::EventBus::getInstance();

    mTickListener = bus.emplaceListener<ll::event::ServerLevelTickEvent>([this](ll::event::ServerLevelTickEvent& ev) {
        auto&       level = ev.level();
        std::string name  = level.getLevelData().mLevelName.get();
        if (!mWorld || *mWorld != name || mLevel != &level) {
            mWorld = name;
            mLevel = &level;
            mSink.setWorld(name);
            mClaims.clear();
            mSettle = kSettleTicks;
        }

        std::unordered_map<int, ::Dimension*> dimensions;
        level.forEachPlayer([&](::Player& player) {
            auto& dim                                          = player.getDimension();
            dimensions[static_cast<int>(dim.getDimensionId())] = &dim;
            return true;
        });

        std::unordered_map<std::int64_t, ClaimRow>     now;
        std::unordered_map<std::int64_t, std::string>  villageOf;
        std::unordered_map<std::string, VillageState>  villages;
        for (auto const& [dimId, dim] : dimensions) {
            auto& manager = dim->mVillageManager;
            if (!manager) continue;
            for (auto const& [uuid, village] : manager->mVillages.get()) {
                if (!village) continue;
                auto const&  b = village->mBounds.get();
                VillageState state;
                state.bounds = {
                    {b.min.x, b.min.y, b.min.z},
                    {b.max.x, b.max.y, b.max.z}
                };
                state.center = boxCenterBlock(state.bounds);
                for (auto const& [actorId, slots] : village->mClaimedPOIs.get()) {
                    auto&      row = now[actorId.rawID];
                    ClaimEntry entry{actorId.rawID, std::nullopt};
                    for (int kind = 0; kind < 3; ++kind) {
                        if (auto poi = slots[kind].lock()) {
                            auto const& p = poi->mPosition.get();
                            row[kind]     = BlockPos{p.x, p.y, p.z};
                            if (kind == 0) entry.bed = row[kind];
                        }
                    }
                    state.claims.push_back(entry);
                    villageOf[actorId.rawID] = uuid.asString();
                }
                auto const& dwellers = village->mDwellers.get();
                for (auto const& [id, data] : dwellers[0]) state.villagers.push_back(id.rawID);
                for (auto const& [id, data] : dwellers[1]) state.golems.push_back(id.rawID);
                villages[uuid.asString()] = std::move(state);
            }
        }

        if (mSettle > 0) {
            --mSettle;
            mClaims = std::move(now);
            mVillageStates.clear(); // after settling, every village gets a "seen" record with its centre and tables
            return;
        }

        auto tick    = currentTick(level);

        // villages.jsonl: centre moves and golems joining or leaving the golem list (12-03).
        auto golemAt = [&level](std::int64_t id) -> std::optional<Vec3> {
            auto* a = level.fetchEntity(::ActorUniqueID{id}, false);
            if (!a || !a->isAlive()) return std::nullopt;
            auto f = a->getFeetPos();
            return Vec3{f.x, f.y, f.z};
        };
        for (auto const& [id, state] : villages) {
            auto prev = mVillageStates.find(id);
            if (auto rec = centerRecord(tick, id, prev == mVillageStates.end() ? nullptr : &prev->second, &state)) mSink.write("villages", *rec);
            if (prev == mVillageStates.end()) continue;
            for (auto const& rec : golemListRecords(tick, id, prev->second, state, golemAt)) mSink.write("villages", rec);
        }
        for (auto const& [id, state] : mVillageStates) {
            if (villages.contains(id)) continue;
            if (auto rec = centerRecord(tick, id, &state, nullptr)) mSink.write("villages", *rec);
        }
        mVillageStates = std::move(villages);
        bool changed = false;
        auto write   = [&](std::int64_t villager, int kind, std::optional<BlockPos> const& before, std::optional<BlockPos> const& after) {
            changed          = true;
            char const* what = after ? (before ? "change" : "claim") : "release";
            auto        vit  = villageOf.find(villager);
            mSink.write(
                "claims",
                {
                    {"t",        tick                                                                        },
                    {"kind",     what                                                                        },
                    {"villager", villager                                                                    },
                    {"poi",      kind                                                                        },
                    {"pos",      posJson(after)                                                              },
                    {"before",   posJson(before)                                                             },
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
        mClaims = std::move(now);
        if (changed && mOnClaimsChanged) mOnClaimsChanged();
    });

}

void Recorder::recordGolem(::Actor& golem, Vec3 const& p, bool fromEvent) {
    auto           level = ll::service::getLevel();
    nlohmann::json rec   = {
        {"t",       level ? nlohmann::json(currentTick(*level)) : nlohmann::json()},
        {"kind",    "spawn"                                                       },
        {"pos",     nlohmann::json::array({p.x, p.y, p.z})                        },
        {"seen",    fromEvent ? "event" : "look"                                  },
        {"village", nullptr                                                       },
    };
    // The village whose box (grown by 16) holds the spawn: centre, ring, spot, golem cap.
    auto& manager = golem.getDimension().mVillageManager;
    if (manager) {
        for (auto const& [uuid, village] : manager->mVillages.get()) {
            if (!village) continue;
            auto const& b = village->mBounds.get();
            RealBox     box{{b.min.x, b.min.y, b.min.z}, {b.max.x, b.max.y, b.max.z}};
            if (!inside(p, growBox(box, 16))) continue;
            auto const& dwellers = village->mDwellers.get();
            auto        center   = boxCenterBlock(box);
            auto        r        = golemRecord(center, p, static_cast<int>(dwellers[0].size()), static_cast<int>(dwellers[1].size()));
            rec["village"]       = uuid.asString();
            rec["center"]        = nlohmann::json::array({center.x, center.y, center.z});
            rec["ring"]          = r.ring;
            rec["spot"]          = r.spot;
            rec["cap"]           = r.cap;
            rec["used"]          = r.used;
            break;
        }
    }
    mSink.write("golems", rec);
}

void Recorder::stop() {
    auto& bus = ll::event::EventBus::getInstance();
    if (mTickListener) bus.removeListener(mTickListener);
    mTickListener.reset();
}

} // namespace vv
