#include "game/VillageReader.h"

#include <unordered_map>

#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/entity/components_json_legacy/EconomyTradeableComponent.h"
#include "mc/entity/components_json_legacy/SchedulerComponent.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/platform/UUID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ai/village/POIInstance.h"
#include "mc/world/actor/ai/village/Village.h"
#include "mc/world/actor/ai/village/VillageManager.h"
#include "mc/world/item/ItemInstance.h"
#include "mc/world/item/trading/MerchantRecipe.h"
#include "mc/world/item/trading/MerchantRecipeList.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/Tick.h"
#include "mc/world/level/dimension/Dimension.h"

namespace vv {

namespace {

BlockPos toPos(::BlockPos const& p) { return {p.x, p.y, p.z}; }
Vec3     toVec(::Vec3 const& v) { return {v.x, v.y, v.z}; }

nlohmann::json posJson(BlockPos const& p) { return nlohmann::json::array({p.x, p.y, p.z}); }

nlohmann::json itemJson(::ItemInstance const& item) {
    if (item.mCount == 0) return nullptr;
    return {{"id", item.getTypeName()}, {"count", static_cast<int>(item.mCount)}};
}

PoiInfo poiOf(::POIInstance const& poi, int kind) {
    PoiInfo info;
    info.pos      = toPos(poi.mPosition.get());
    info.kind     = kind;
    info.name     = poi.mName.get().getString();
    info.owners   = poi.mOwnerCount;
    info.capacity = poi.mOwnerCapacity;
    return info;
}

} // namespace

std::uint64_t currentTick(::Level& level) { return level.getCurrentTick().tickID; }

std::vector<VillageSnapshot> readVillages(::Dimension& dimension, ::Level& level) {
    std::vector<VillageSnapshot> out;
    auto&                        manager = dimension.mVillageManager;
    if (!manager) return out;

    for (auto const& [uuid, village] : manager->mVillages.get()) {
        if (!village) continue;
        VillageSnapshot snap;
        snap.id             = uuid.asString();
        auto const& bounds  = village->mBounds.get();
        snap.bounds         = {toVec(bounds.min), toVec(bounds.max)};

        std::unordered_map<std::int64_t, VillagerInfo> villagers;
        auto touch = [&](std::int64_t id) -> VillagerInfo& {
            auto& v = villagers[id];
            v.id    = id;
            return v;
        };

        for (auto const& [actorId, slots] : village->mClaimedPOIs.get()) {
            auto& v = touch(actorId.rawID);
            for (int kind = 0; kind < 3; ++kind) {
                auto poi = slots[kind].lock();
                if (!poi) continue;
                auto info    = poiOf(*poi, kind);
                info.ownerId = actorId.rawID;
                snap.pois.push_back(info);
                (kind == 0 ? v.bed : kind == 1 ? v.meeting : v.jobsite) = info.pos;
            }
        }

        auto const& unclaimed = village->mUnclaimedPOIStacks.get();
        for (int kind = 0; kind < 3; ++kind) {
            for (auto const& weak : unclaimed[kind]) {
                if (auto poi = weak.lock()) snap.pois.push_back(poiOf(*poi, kind));
            }
        }

        int role = 0;
        for (auto const& roleMap : village->mDwellers.get()) {
            for (auto const& entry : roleMap) touch(entry.first.rawID).role = role;
            ++role;
        }

        for (auto const& [actorId, tick] : village->mVillagerWorkTimestamps.get()) {
            touch(actorId.rawID).lastWorkTick = tick.tickID;
        }

        for (auto& [id, v] : villagers) {
            if (auto* actor = level.fetchEntity(::ActorUniqueID{id}, false)) {
                v.loaded  = true;
                v.pos     = toVec(actor->getPosition());
                v.type    = actor->getTypeName();
                v.variant = actor->getVariant();
                v.baby    = actor->isBaby();
                if (auto scheduler = actor->getEntityContext().tryGetComponent<::SchedulerComponent>()) {
                    v.scheduleIndex = scheduler->mCurrentEventIndex;
                }
            }
            snap.villagers.push_back(v);
        }
        out.push_back(std::move(snap));
    }
    return out;
}

nlohmann::json readTrades(::Actor& villager) {
    auto component = villager.getEntityContext().tryGetComponent<::EconomyTradeableComponent>();
    if (!component) return nullptr;
    nlohmann::json recipes = nlohmann::json::array();
    if (auto const& offers = component->mOffers; offers) {
        for (auto const& r : offers->mRecipeList.get()) {
            recipes.push_back({
                {"buyA",      itemJson(r.mBuyA.get())     },
                {"buyB",      itemJson(r.mBuyB.get())     },
                {"sell",      itemJson(r.mSell.get())     },
                {"buyCountA", r.mBuyCountA                },
                {"buyCountB", r.mBuyCountB                },
                {"uses",      r.mUses                     },
                {"maxUses",   r.mMaxUses                  },
                {"demand",    r.mDemand                   },
                {"multA",     r.mPriceMultiplierA         },
                {"multB",     r.mPriceMultiplierB         },
                {"tier",      r.mTier                     },
                {"traderExp", r.mTraderExp                },
            });
        }
    }
    return {
        {"recipes",             recipes                         },
        {"riches",              component->mRiches              },
        {"heroDemandDiscount",  component->mHeroDemandDiscount  },
        {"nearbyCuredDiscount", component->mNearbyCuredDiscount },
    };
}

nlohmann::json toJson(VillageSnapshot const& s) {
    nlohmann::json pois = nlohmann::json::array();
    for (auto const& p : s.pois) {
        pois.push_back({
            {"pos",      posJson(p.pos)                                           },
            {"kind",     p.kind                                                   },
            {"name",     p.name                                                   },
            {"owner",    p.ownerId ? nlohmann::json(*p.ownerId) : nlohmann::json()},
            {"owners",   p.owners                                                 },
            {"capacity", p.capacity                                               },
        });
    }
    nlohmann::json villagers = nlohmann::json::array();
    for (auto const& v : s.villagers) {
        auto opt = [](auto const& o) { return o ? posJson(*o) : nlohmann::json(); };
        villagers.push_back({
            {"id",       v.id                                                                },
            {"role",     v.role                                                              },
            {"loaded",   v.loaded                                                            },
            {"pos",      nlohmann::json::array({v.pos.x, v.pos.y, v.pos.z})                  },
            {"type",     v.type                                                              },
            {"variant",  v.variant                                                           },
            {"baby",     v.baby                                                              },
            {"schedule", v.scheduleIndex ? nlohmann::json(*v.scheduleIndex) : nlohmann::json()},
            {"lastWork", v.lastWorkTick ? nlohmann::json(*v.lastWorkTick) : nlohmann::json()  },
            {"bed",      opt(v.bed)                                                          },
            {"meeting",  opt(v.meeting)                                                      },
            {"jobsite",  opt(v.jobsite)                                                      },
        });
    }
    return {
        {"village",   s.id                                                                       },
        {"boundsMin", nlohmann::json::array({s.bounds.min.x, s.bounds.min.y, s.bounds.min.z})},
        {"boundsMax", nlohmann::json::array({s.bounds.max.x, s.bounds.max.y, s.bounds.max.z})},
        {"pois",      pois                                                                       },
        {"villagers", villagers                                                                  },
    };
}

} // namespace vv
