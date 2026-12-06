#include "sites/IfdGame.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <exception>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/command/runtime/ParamKind.h"
#include "ll/api/command/runtime/RuntimeCommand.h"
#include "ll/api/command/runtime/RuntimeOverload.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/entity/MobDieEvent.h"
#include "ll/api/event/world/ServerLevelTickEvent.h"
#include "ll/api/service/Bedrock.h"

#include "mc/deps/core/math/Vec3.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/ecs/gamerefs_entity/EntityContext.h"
#include "mc/entity/components_json_legacy/ContainerComponent.h"
#include "mc/world/inventory/FillingContainer.h"
#include "mc/legacy/ActorUniqueID.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/world/Container.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorDamageSource.h"
#include "mc/world/actor/Mob.h"
#include "mc/world/actor/ai/village/POIInstance.h"
#include "mc/world/actor/ai/village/Village.h"
#include "mc/world/actor/ai/village/VillageManager.h"
#include "mc/world/actor/item/ItemActor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/dimension/Dimension.h"
#include "mc/world/level/storage/LevelData.h"
#include "mc/world/phys/AABB.h"

#include "core/VillageFormula.h"
#include "game/VillageReader.h"
#include "sites/IfdLogic.h"

namespace vv::ifd {

namespace {

constexpr char const* PREFIX = "§e[刷铁塔]§r ";

std::string causeName(SharedTypes::Legacy::ActorDamageCause cause) {
    using C = SharedTypes::Legacy::ActorDamageCause;
    switch (cause) {
    case C::None:
        return "none";
    case C::Override:
        return "override";
    case C::Contact:
        return "contact";
    case C::EntityAttack:
        return "entityAttack";
    case C::Projectile:
        return "projectile";
    case C::Suffocation:
        return "suffocation";
    case C::Fall:
        return "fall";
    case C::Fire:
        return "fire";
    case C::FireTick:
        return "fireTick";
    case C::Lava:
        return "lava";
    case C::Drowning:
        return "drowning";
    case C::BlockExplosion:
        return "blockExplosion";
    case C::EntityExplosion:
        return "entityExplosion";
    case C::Void:
        return "void";
    case C::Magic:
        return "magic";
    case C::Wither:
        return "wither";
    case C::Anvil:
        return "anvil";
    case C::FallingBlock:
        return "fallingBlock";
    case C::Piston:
        return "piston";
    case C::Magma:
        return "magma";
    case C::Lightning:
        return "lightning";
    case C::Freezing:
        return "freezing";
    case C::Campfire:
        return "campfire";
    case C::SoulCampfire:
        return "soulCampfire";
    default:
        return std::to_string(static_cast<int>(cause));
    }
}

std::tm localNow() {
    std::time_t now = std::time(nullptr);
    std::tm     tm{};
    localtime_s(&tm, &now);
    return tm;
}

Vec3 toVec(::Vec3 const& v) { return {v.x, v.y, v.z}; }

// The game side of World: one local world, read through the player's dimension (the sites are in the overworld).
class LevelWorld final : public World {
public:
    LevelWorld(::Level& level, std::filesystem::path dataDir, std::string worldName, JsonlSink& sink)
    : mLevel(level),
      mDataDir(std::move(dataDir)),
      mWorldName(std::move(worldName)),
      mSink(sink) {}

    void setOrigin(::CommandOrigin const& origin) {
        mOrigin = origin.clone();
        if (auto* e = origin.getEntity(); e && e->isPlayer()) mPlayerId = e->getOrCreateUniqueID();
    }

    [[nodiscard]] std::uint64_t tick() const override { return currentTick(mLevel); }

    void say(std::string const& text) override {
        auto msg = PREFIX + text;
        mLevel.forEachPlayer([&](::Player& p) {
            p.sendMessage(msg);
            return true;
        });
    }

    bool run(std::string const& command) override {
        if (!mOrigin) return false;
        auto out = ll::command::CommandRegistrar::getInstance(false).executeCommand(command, *mOrigin);
        return out.mSuccessCount > 0;
    }

    [[nodiscard]] std::optional<Vec3> player() const override {
        auto* p = thePlayer();
        if (!p) return std::nullopt;
        return toVec(p->getFeetPos());
    }

    [[nodiscard]] int timeOfDay() const override { return ((mLevel.getTime() % 24000) + 24000) % 24000; }

    [[nodiscard]] std::string block(BlockPos const& p) const override {
        auto*      r = region();
        ::BlockPos pos{p.x, p.y, p.z};
        if (!r || !r->hasChunksAt(pos, 0, false)) return {};
        return r->getBlock(pos).getTypeName();
    }

    [[nodiscard]] std::vector<BlockPos> containers(BlockBox const& box) const override {
        static std::set<std::string, std::less<>> const kinds{"minecraft:chest", "minecraft:trapped_chest", "minecraft:barrel", "minecraft:hopper"};
        std::vector<BlockPos> out;
        auto*                 r = region();
        if (!r) return out;
        for (int y = box.min.y; y <= box.max.y; ++y) {
            for (int x = box.min.x; x <= box.max.x; ++x) {
                for (int z = box.min.z; z <= box.max.z; ++z) {
                    ::BlockPos pos{x, y, z};
                    if (!r->hasChunksAt(pos, 0, false)) continue; // that column's chunk is not loaded: skipped
                    if (kinds.contains(r->getBlock(pos).getTypeName())) out.push_back({x, y, z});
                }
            }
        }
        return out;
    }

    [[nodiscard]] std::optional<ContainerInfo> container(BlockPos const& p) const override {
        auto*      r = region();
        ::BlockPos pos{p.x, p.y, p.z};
        if (!r || !r->hasChunksAt(pos, 0, false)) return std::nullopt;
        // 12-05 third trial: only a block's own container. tryGetContainer also hands back a minecart with hopper standing
        // there, and the sliding cart was counted again for every block it touched.
        if (!r->getBlockEntity(pos)) return std::nullopt;
        auto c = r->tryGetContainer(pos);
        if (!c) return std::nullopt;
        ContainerInfo info;
        info.size = c->getContainerSize();
        for (int i = 0; i < info.size; ++i) {
            auto const& item  = c->getItem(i);
            int         count = item.mCount;
            if (count == 0) continue;
            auto type = item.getTypeName();
            if (type.empty()) continue;
            if (type == "minecraft:iron_ingot") info.iron += count;
            else if (type == "minecraft:poppy") info.poppy += count;
            info.sig += std::format("{}:{}:{};", i, type, count);
        }
        return info;
    }

    // 12-05: a minecart with hopper keeps its items in the entity's ContainerComponent (read only, never changed).
    // 12-05 second trial: with where each cart stands, and only carts whose feet are within radius (not just in the box).
    [[nodiscard]] std::vector<CartInfo> carts(Vec3 const& c, double radius) const override {
        std::vector<CartInfo> out;
        auto*                      r = region();
        if (!r) return out;
        auto   f = static_cast<float>(radius);
        ::AABB box{::Vec3{static_cast<float>(c.x) - f, static_cast<float>(c.y) - f, static_cast<float>(c.z) - f},
                   ::Vec3{static_cast<float>(c.x) + f, static_cast<float>(c.y) + f, static_cast<float>(c.z) + f}};
        for (auto* a : r->getEntities(box, 0.0f)) {
            if (!a || !a->isAlive() || a->getTypeName() != "minecraft:hopper_minecart") continue;
            auto feet = toVec(a->getFeetPos());
            if (std::hypot(feet.x - c.x, feet.y - c.y, feet.z - c.z) > radius) continue;
            ContainerInfo info;
            if (auto comp = a->getEntityContext().tryGetComponent<::ContainerComponent>()) {
                ::Container const& box2 = comp->mContainer.get();
                info.size               = box2.getContainerSize();
                for (int i = 0; i < info.size; ++i) {
                    auto const& item  = box2.getItem(i);
                    int         count = item.mCount;
                    if (count == 0) continue;
                    auto type = item.getTypeName();
                    if (type.empty()) continue;
                    if (type == "minecraft:iron_ingot") info.iron += count;
                    else if (type == "minecraft:poppy") info.poppy += count;
                    info.sig += std::format("{}:{}:{};", i, type, count);
                }
            } else {
                info.size = -1; // no container component found: contents unknown
            }
            out.push_back({feet, info});
        }
        return out;
    }

    // Item entities with their stack (R1 counts what each pit's golems dropped; read only).
    [[nodiscard]] std::vector<Drop> drops(Vec3 const& c, double radius) const override {
        std::vector<Drop> out;
        auto*             r = region();
        if (!r) return out;
        auto   f = static_cast<float>(radius);
        ::AABB box{::Vec3{static_cast<float>(c.x) - f, static_cast<float>(c.y) - f, static_cast<float>(c.z) - f},
                   ::Vec3{static_cast<float>(c.x) + f, static_cast<float>(c.y) + f, static_cast<float>(c.z) + f}};
        for (auto* a : r->getEntities(box, 0.0f)) {
            if (!a || !a->isAlive() || a->getTypeName() != "minecraft:item") continue;
            auto feet = toVec(a->getFeetPos());
            if (std::hypot(feet.x - c.x, feet.y - c.y, feet.z - c.z) > radius) continue;
            auto const& stack = static_cast<::ItemActor*>(a)->item();
            out.push_back({a->getOrCreateUniqueID().rawID, feet, stack.getTypeName(), static_cast<int>(stack.mCount)});
        }
        return out;
    }

    [[nodiscard]] std::vector<EntityRef> entities(std::string_view type, Vec3 const& c, double radius) const override {
        std::vector<EntityRef> out;
        auto*                  r = region();
        if (!r) return out;
        auto       f = static_cast<float>(radius);
        ::AABB     box{::Vec3{static_cast<float>(c.x) - f, static_cast<float>(c.y) - f, static_cast<float>(c.z) - f},
                   ::Vec3{static_cast<float>(c.x) + f, static_cast<float>(c.y) + f, static_cast<float>(c.z) + f}};
        for (auto* a : r->getEntities(box, 0.0f)) {
            if (!a || !a->isAlive() || a->getTypeName() != type) continue;
            auto feet = toVec(a->getFeetPos());
            if (std::hypot(feet.x - c.x, feet.y - c.y, feet.z - c.z) > radius) continue;
            out.push_back({a->getOrCreateUniqueID().rawID, feet});
        }
        return out;
    }

    void remove(std::int64_t id) override {
        if (auto* a = mLevel.fetchEntity(::ActorUniqueID{id}, false)) a->remove();
    }

    // 12-06: the "monster" family from the entity's type_family, the same test as /kill @e[family=monster].
    [[nodiscard]] std::vector<EntityRef> monsters(BlockBox const& b) const override {
        static ::HashedString const monster("monster");
        std::vector<EntityRef>      out;
        auto*                       r = region();
        if (!r) return out;
        ::AABB box{::Vec3{static_cast<float>(b.min.x), static_cast<float>(b.min.y), static_cast<float>(b.min.z)},
                   ::Vec3{static_cast<float>(b.max.x + 1), static_cast<float>(b.max.y + 1), static_cast<float>(b.max.z + 1)}};
        for (auto* a : r->getEntities(box, 0.0f)) {
            if (!a || !a->isAlive() || a->isPlayer() || !a->hasFamily(monster)) continue;
            auto feet = toVec(a->getFeetPos());
            if (feet.x < b.min.x || feet.x >= b.max.x + 1 || feet.y < b.min.y || feet.y >= b.max.y + 1 || feet.z < b.min.z
                || feet.z >= b.max.z + 1)
                continue;
            out.push_back({a->getOrCreateUniqueID().rawID, feet, a->getTypeName()});
        }
        return out;
    }

    // The village that holds the bed at head (or its foot) as a villager's bed: the bed is claimed; centre of its box.
    [[nodiscard]] CenterBed centerBed(BlockPos const& head) const override {
        auto* p = thePlayer();
        if (!p) return {};
        auto& manager = p->getDimension().mVillageManager;
        if (!manager) return {};
        for (auto const& [uuid, village] : manager->mVillages.get()) {
            if (!village) continue;
            for (auto const& [actorId, slots] : village->mClaimedPOIs.get()) {
                auto poi = slots[0].lock();
                if (!poi) continue;
                auto const& q = poi->mPosition.get();
                if (q.x != head.x || q.y != head.y || (q.z != head.z && q.z != head.z - 1)) continue;
                auto const& b = village->mBounds.get();
                return {
                    true,
                    boxCenterBlock({
                        {b.min.x, b.min.y, b.min.z},
                        {b.max.x, b.max.y, b.max.z}
                    })
                };
            }
        }
        return {};
    }

    [[nodiscard]] std::optional<VillageGolems> villageAround(BlockPos const& p) const override {
        auto* pl = thePlayer();
        if (!pl) return std::nullopt;
        auto& manager = pl->getDimension().mVillageManager;
        if (!manager) return std::nullopt;
        for (auto const& [uuid, village] : manager->mVillages.get()) {
            if (!village) continue;
            auto const& b = village->mBounds.get();
            if (p.x < b.min.x || p.x > b.max.x || p.y < b.min.y || p.y > b.max.y || p.z < b.min.z || p.z > b.max.z) continue;
            VillageGolems v;
            v.bounds = {
                {b.min.x, b.min.y, b.min.z},
                {b.max.x, b.max.y, b.max.z}
            };
            for (auto const& [id, data] : village->mDwellers.get()[1]) v.golems.push_back(id.rawID);
            return v;
        }
        return std::nullopt;
    }

    // T10 (12-05): the same reading as /vv probe and the village display (game/VillageReader).
    [[nodiscard]] std::vector<VillageSnapshot> villages() const override {
        auto* p = thePlayer();
        if (!p) return {};
        return readVillages(p->getDimension(), mLevel);
    }

    [[nodiscard]] std::optional<nlohmann::json> load(std::string_view name) const override {
        return readJsonFile(worldFile(mDataDir, mWorldName, std::string(name) + ".json"));
    }
    void save(std::string_view name, nlohmann::json const& value) override {
        if (!writeJsonFile(worldFile(mDataDir, mWorldName, std::string(name) + ".json"), value)) say(std::format("记录写不进：{}", name));
    }
    void append(std::string_view stream, nlohmann::json const& value) override { mSink.write(stream, value); }

    [[nodiscard]] std::string clock() const override {
        auto tm = localNow();
        return std::format("{:02}:{:02}", tm.tm_hour, tm.tm_min);
    }
    [[nodiscard]] std::string today() const override {
        auto tm = localNow();
        return std::format("{:04}-{:02}-{:02}", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    }

    // Items near R1 (the only polled entities): every one in the box around the eight pits (12-05: x 2988..3072).
    [[nodiscard]] std::vector<Drop> r1Items() const { return drops({3030, 285, 0}, 50); }

private:
    ::Player* thePlayer() const {
        ::Player* p = mPlayerId ? mLevel.getPlayer(*mPlayerId) : nullptr;
        if (!p) {
            mLevel.forEachPlayer([&](::Player& pl) {
                p = &pl;
                return false;
            });
        }
        return p;
    }
    ::BlockSource* region() const {
        auto* p = thePlayer();
        if (!p) return nullptr;
        auto& dim = p->getDimension();
        if (static_cast<int>(dim.getDimensionId()) != 0) return nullptr; // only the overworld
        return &dim.getBlockSourceFromMainChunkSource();
    }

    ::Level&                         mLevel;
    std::filesystem::path            mDataDir;
    std::string                      mWorldName;
    JsonlSink&                       mSink;
    std::unique_ptr<::CommandOrigin> mOrigin;
    std::optional<::ActorUniqueID>   mPlayerId;
};

} // namespace

struct Game::Impl {
    std::filesystem::path mDataDir;
    JsonlSink&            mSink;

    ::Level const*              mLevel = nullptr;
    std::string                 mWorldName;
    std::unique_ptr<LevelWorld> mWorld; // declared before mSites: the sites go first
    std::unique_ptr<Sites>      mSites;

    // Filled by the event listeners, handed to the sites at the next server tick.
    std::vector<std::pair<std::int64_t, Vec3>>        mGolemSpawns;
    std::vector<Vec3>                                 mCatSpawns;
    std::vector<std::pair<std::int64_t, std::string>> mGolemDeaths;
    std::unordered_set<std::int64_t>                  mItemsSeen;
    bool                                              mWatchingItems = false;
    std::string                                       mLastError;

    ll::event::ListenerPtr mTick, mDie;

    Impl(std::filesystem::path dataDir, JsonlSink& sink) : mDataDir(std::move(dataDir)), mSink(sink) {}

    void reset() {
        mSites.reset();
        mWorld.reset();
        mLevel = nullptr;
        mWorldName.clear();
        mGolemSpawns.clear();
        mCatSpawns.clear();
        mGolemDeaths.clear();
        mItemsSeen.clear();
        mWatchingItems = false;
        mLastError.clear();
    }

    void attach(::Level& level) {
        std::string name = level.getLevelData().mLevelName.get();
        if (mSites && mLevel == &level && mWorldName == name) return;
        reset();
        mLevel     = &level;
        mWorldName = name;
        mWorld     = std::make_unique<LevelWorld>(level, mDataDir, name, mSink);
        mSites     = std::make_unique<Sites>(*mWorld);
    }

    template <class F>
    void guard(F&& fn) {
        try {
            fn();
        } catch (std::exception const& e) {
            std::string what = e.what();
            if (what != mLastError && mWorld) mWorld->say("出错了：" + what);
            mLastError = what;
        }
    }

    void pollItems() {
        if (!mSites->watchesItems()) {
            mItemsSeen.clear();
            mWatchingItems = false;
            return;
        }
        auto items = mWorld->r1Items();
        if (!mWatchingItems) { // items already lying there when R1 starts are not drops
            mWatchingItems = true;
            for (auto const& e : items) mItemsSeen.insert(e.id);
            return;
        }
        for (auto const& e : items) {
            if (mItemsSeen.insert(e.id).second) mSites->onItemSpawn(e);
        }
    }

    void onTick(::Level& level) {
        attach(level);
        guard([&] {
            auto spawns = std::move(mGolemSpawns);
            mGolemSpawns.clear();
            for (auto const& [id, pos] : spawns) mSites->onGolemSpawn(id, pos);
            auto cats = std::move(mCatSpawns);
            mCatSpawns.clear();
            for (auto const& pos : cats) mSites->onCatSpawn(pos);
            auto deaths = std::move(mGolemDeaths);
            mGolemDeaths.clear();
            for (auto const& [id, cause] : deaths) mSites->onGolemDie(id, cause);
            pollItems();
            mSites->onTick();
        });
    }

    void command(std::string const& name, ::CommandOrigin const& origin, ::CommandOutput& output) {
        auto level = ll::service::getLevel();
        if (!level) {
            output.error("{}", "读不到世界");
            return;
        }
        attach(*level);
        mWorld->setOrigin(origin);
        std::optional<Vec3> source;
        if (auto* e = origin.getEntity()) source = toVec(e->getFeetPos());
        guard([&] { mSites->command(name, source); });
        ++output.mSuccessCount;
    }
};

Game::Game(std::filesystem::path dataDir, JsonlSink& sink) : mImpl(std::make_unique<Impl>(std::move(dataDir), sink)) {}

Game::~Game() = default;

void Game::start() {
    auto& bus      = ll::event::EventBus::getInstance();
    auto* impl     = mImpl.get();
    mImpl->mTick   = bus.emplaceListener<ll::event::ServerLevelTickEvent>([impl](ll::event::ServerLevelTickEvent& ev) {
        impl->onTick(ev.level());
    });
    mImpl->mDie = bus.emplaceListener<ll::event::MobDieEvent>([impl](ll::event::MobDieEvent& ev) {
        auto& self = ev.self();
        if (self.getTypeName() != "minecraft:iron_golem") return;
        impl->mGolemDeaths.emplace_back(self.getOrCreateUniqueID().rawID, causeName(ev.source().mCause));
    });
}

void Game::onSpawn(std::int64_t id, std::string const& type, Vec3 const& feet) {
    if (type == "minecraft:iron_golem") {
        mImpl->mGolemSpawns.emplace_back(id, feet);
    } else if (type == "minecraft:cat") {
        mImpl->mCatSpawns.push_back(feet);
    }
}

void Game::stop() {
    auto& bus = ll::event::EventBus::getInstance();
    for (auto* l : {&mImpl->mTick, &mImpl->mDie}) {
        if (*l) bus.removeListener(*l);
        l->reset();
    }
    mImpl->reset();
}

void Game::registerCommands() {
    mImpl->reset();
    auto& registrar = ll::command::CommandRegistrar::getInstance(false);
    auto& command   = registrar.getOrCreateCommand("ifd", "iron-farm-design", CommandPermissionLevel::GameDirectors);
    auto* impl      = mImpl.get();
    // 12-05 second trial: one overload per name (text) made the client list every /ifd line whatever was typed. One
    // enum parameter instead, like /gamerule's: the client offers only the names that start with what is typed.
    std::vector<std::pair<std::string, std::uint64_t>> values;
    for (auto const& name : Sites::names()) values.emplace_back(name, values.size());
    registrar.tryRegisterRuntimeEnum("IfdName", values); // already there (another world this session): same values
    command.runtimeOverload()
        .required("name", ll::command::ParamKind::Enum, "IfdName")
        .execute([impl](::CommandOrigin const& origin, ::CommandOutput& output, ll::command::RuntimeCommand const& self) {
            auto const& p = self["name"];
            if (!p.hold(ll::command::ParamKind::Enum)) {
                output.error("{}", "读不到指令名");
                return;
            }
            auto const& e = p.get<ll::command::ParamKind::Enum>();
            auto const& names = Sites::names();
            // The enum index is the position in Sites::names(); the name the player typed is matched again to be safe.
            auto it = std::find(names.begin(), names.end(), e.name);
            impl->command(it != names.end() ? *it : (e.index < names.size() ? names[e.index] : e.name), origin, output);
        });
}

} // namespace vv::ifd
