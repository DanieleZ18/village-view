#include "game/VillageView.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <string>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "ll/api/event/EventBus.h"
#include "ll/api/event/world/ServerLevelTickEvent.h"
#include "ll/api/service/Bedrock.h"

#include "mc/deps/core/math/Vec3.h"
#include "mc/network/packet/SetTitlePacket.h"
#include "mc/network/packet/SetTitlePacketPayload.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorDefinitionIdentifier.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/Minecraft.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"

#include "core/SpawnRules.h"
#include "core/VillageFormula.h"
#include "game/BlockProbe.h"
#include "game/VillageReader.h"

namespace vv {

namespace {

constexpr double      kDrawNear    = 48;
constexpr double      kGridNear    = 40;
constexpr std::size_t kMaxGolems   = 32;
constexpr int         kDrawEvery   = 10;  // 0.5 s
constexpr int         kGridEvery   = 100; // 5 s
constexpr char const* kBoxParticle = "minecraft:villager_happy";
constexpr char const* kSpawnParticle  = "minecraft:basic_flame_particle";
constexpr char const* kActiveParticle = "minecraft:blue_flame_particle";
constexpr char const* kCenterParticle = "minecraft:endrod";
constexpr char const* kGridParticle   = "minecraft:electric_spark_particle";
constexpr char const* kGolemParticle  = "minecraft:redstone_wire_dust_particle";

Vec3 toVec(::Vec3 const& v) { return {v.x, v.y, v.z}; }

void sendActionBar(::Player& player, std::string const& text) {
    ::SetTitlePacket packet(::SetTitlePacketPayload::TitleType::Actionbar, text, std::nullopt);
    packet.sendTo(player);
}

} // namespace

VillageView::VillageView(std::filesystem::path stateFile) : mStateFile(std::move(stateFile)) { load(); }

void VillageView::start() {
    auto& bus     = ll::event::EventBus::getInstance();
    mTickListener = bus.emplaceListener<ll::event::ServerLevelTickEvent>([this](ll::event::ServerLevelTickEvent& ev) {
        onTick(ev.level());
    });
}

void VillageView::addGolem(Vec3 const& p) {
    mGolems.push_back({static_cast<int>(std::floor(p.x)), static_cast<int>(std::floor(p.y)), static_cast<int>(std::floor(p.z))});
    while (mGolems.size() > kMaxGolems) mGolems.pop_front();
    mDirty = true;
}

void VillageView::stop() {
    auto& bus = ll::event::EventBus::getInstance();
    if (mTickListener) bus.removeListener(mTickListener);
    mTickListener.reset();
}

void VillageView::setEnabled(bool on) {
    mEnabled = on;
    markDirty();
    save();
}

std::optional<bool> VillageView::toggle(std::string const& name) {
    bool* flag = name == "box"    ? &mToggles.box
               : name == "spawn"  ? &mToggles.spawn
               : name == "active" ? &mToggles.active
               : name == "grid"   ? &mToggles.grid
               : name == "golems" ? &mToggles.golems
               : name == "bar"    ? &mToggles.bar
                                  : nullptr;
    if (!flag) return std::nullopt;
    *flag = !*flag;
    markDirty();
    save();
    return *flag;
}

void VillageView::setAll(bool on) {
    mToggles = {on, on, on, on, on, on};
    markDirty();
    save();
}

void VillageView::setSimDistance(int distance) {
    mSim = distance;
    markDirty();
    save();
}

std::size_t VillageView::clearGolems() {
    auto n = mGolems.size();
    mGolems.clear();
    mDirty = true;
    return n;
}

void VillageView::markDirty() {
    mDirty     = true;
    mGridDirty = true;
}

VillageView::Frame VillageView::frameFor(::Level& level, ::Player& player) const {
    Frame f;
    auto  eye      = toVec(player.getHeadPos());
    auto  villages = readVillages(player.getDimension(), level);
    double best    = std::numeric_limits<double>::max();
    for (auto& v : villages) {
        if (!inside(eye, growBox(v.bounds, 64))) continue;
        auto   c = boxCenterBlock(v.bounds);
        double d = dist2(eye, {c.x + 0.5, c.y + 0.5, c.z + 0.5});
        if (d < best) {
            best      = d;
            f.village = std::move(v);
        }
    }
    if (!f.village) return f;
    f.center    = boxCenterBlock(f.village->bounds);
    f.spawn     = spawnBox(f.village->bounds);
    f.active    = activationBox(f.village->bounds, mSim);
    f.activated = inside(eye, f.active);
    f.stats     = villageStats(*f.village, currentTick(level));
    f.cond      = evaluateConditions(f.stats);
    return f;
}

void VillageView::updateGrid(::Dimension& dimension, BlockBox const& spawn) {
    auto&                                         region = dimension.getBlockSourceFromMainChunkSource();
    std::unordered_map<std::uint64_t, std::optional<BlockInfo>> cache;
    BlockReader read = [&](int x, int y, int z) -> std::optional<BlockInfo> {
        auto key = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x) & 0x3FFFFF) << 42)
                 | (static_cast<std::uint64_t>(static_cast<std::uint32_t>(y) & 0xFFFFF) << 22)
                 | (static_cast<std::uint64_t>(static_cast<std::uint32_t>(z) & 0x3FFFFF));
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
        auto info = readBlockInfo(region, x, y, z);
        cache.emplace(key, info);
        return info;
    };
    mGrid     = findSpawnableSpots(spawn, read);
    mGridBox  = spawn;
    mGridTick = mTicks;
}

void VillageView::onTick(::Level& level) {
    ++mTicks;
    ++mRateTicks;
    if (auto real = std::chrono::steady_clock::now(); real - mRateAt >= std::chrono::seconds(1)) {
        if (mRateAt.time_since_epoch().count()) mRate = static_cast<double>(mRateTicks) / 20.0 / std::chrono::duration<double>(real - mRateAt).count();
        mRateAt    = real;
        mRateTicks = 0;
    }
    if (mSkipLeft) { // fast-forward: back to speed 1 after the asked game time, whether the display is on or not
        auto now = currentTick(level);
        if (!mSkipFrom) mSkipFrom = now;
        if (now >= mSkipFrom + mSkipLeft) {
            auto minutes = mSkipLeft / 1200;
            mSkipLeft    = 0;
            mSkipFrom    = 0;
            mSpeed       = 1;
            if (auto mc = ll::service::getMinecraft(false)) mc->setSimTimeScale(1.0f);
            level.forEachPlayer([&](::Player& player) {
                player.sendMessage("§e[village-view] 快进完了：过了 " + std::to_string(minutes) + " 分钟游戏时间，回到 1 倍§r");
                return true;
            });
            mDirty = true;
        }
    }
    if (!mEnabled) return;
    if (!mDirty && mTicks % kDrawEvery != 0) return;
    mDirty = false;
    level.forEachPlayer([&](::Player& player) {
        auto frame = frameFor(level, player);
        if (frame.village && (mGridDirty || !mGridBox || !(*mGridBox == frame.spawn) || mTicks - mGridTick >= kGridEvery)) {
            updateGrid(player.getDimension(), frame.spawn);
        }
        draw(level, player, frame);
        return true;
    });
    mGridDirty = false;
}

void VillageView::draw(::Level& level, ::Player& player, Frame const& f) {
    auto& dimension = player.getDimension();
    auto  here      = toVec(player.getPosition());
    auto  emit      = [&](char const* id, Vec3 const& p, double near) {
        if (dist2(p, here) > near * near) return;
        level.spawnParticleEffect(id, ::Vec3(static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)), &dimension);
    };

    if (f.village) {
        if (mToggles.box) {
            for (auto const& p : edgePoints(f.village->bounds, 2)) emit(kBoxParticle, p, kDrawNear);
            for (double dy = 0; dy <= 3; dy += 0.5) emit(kCenterParticle, {f.center.x + 0.5, f.center.y + 0.6 + dy, f.center.z + 0.5}, kDrawNear);
        }
        if (mToggles.spawn) {
            for (auto const& p : edgePoints(blockBoxToReal(f.spawn), 1)) emit(kSpawnParticle, p, kDrawNear);
        }
        if (mToggles.active) {
            for (auto const& p : edgePoints(f.active, 4)) emit(kActiveParticle, p, kDrawNear);
            double sliceY = std::round(toVec(player.getHeadPos()).y * 2) / 2;
            for (auto const& p : slicePoints(f.active, sliceY, 4)) emit(kActiveParticle, p, kDrawNear);
        }
        if (mToggles.grid) {
            for (auto const& s : mGrid) emit(kGridParticle, {s.x + 0.5, s.y + 0.12, s.z + 0.5}, kGridNear);
        }
    }
    if (mToggles.golems) {
        for (auto const& g : mGolems) {
            emit(kGolemParticle, {g.x + 0.5, g.y + 0.25, g.z + 0.5}, kDrawNear);
            emit(kGolemParticle, {g.x + 0.5, g.y + 0.75, g.z + 0.5}, kDrawNear);
        }
    }
    if (mToggles.bar) {
        sendActionBar(
            player,
            (f.village ? formatActionBar(f.stats, f.cond, f.activated, static_cast<int>(mGrid.size())) : std::string("读到：附近没有村庄"))
                + (mSpeed != 1 ? " | §e×" + std::to_string(mSpeed) + "(实" + std::to_string(static_cast<int>(mRate + 0.5)) + ")" + (mSkipLeft ? " 剩" + std::to_string((mSkipFrom + mSkipLeft - std::min(mSkipFrom + mSkipLeft, currentTick(level)) + 1199) / 1200) + "分" : std::string()) + "§r" : std::string())
        );
    }
}

std::vector<std::string> VillageView::info(::Player& player) {
    auto level = ll::service::getLevel();
    if (!level) return {"读不到：没有世界"};
    auto      f = frameFor(*level, player);
    InfoInput in;
    in.village = f.village ? &*f.village : nullptr;
    if (!f.village) return formatInfo(in);
    if (!mGridBox || !(*mGridBox == f.spawn)) updateGrid(player.getDimension(), f.spawn);
    in.stats        = f.stats;
    in.cond         = f.cond;
    in.center       = f.center;
    in.spawn        = f.spawn;
    in.active       = f.active;
    in.activated    = f.activated;
    in.simDistance  = mSim;
    in.spawnable    = static_cast<int>(mGrid.size());
    in.recentGolems = {mGolems.begin(), mGolems.end()};
    auto lines      = formatInfo(in);
    auto head       = bedHeadAt(player.getDimension().getBlockSourceFromMainChunkSource(), f.center);
    lines.push_back(std::string("中心那格：") + (head ? (*head ? "床头" : "床脚") : "不是床"));
    return lines;
}

void VillageView::save() const {
    nlohmann::json j = {
        {"enabled", mEnabled},
        {"sim",     mSim    },
        {"toggles",
         {{"box", mToggles.box},
          {"spawn", mToggles.spawn},
          {"active", mToggles.active},
          {"grid", mToggles.grid},
          {"golems", mToggles.golems},
          {"bar", mToggles.bar}}},
    };
    std::error_code ec;
    std::filesystem::create_directories(mStateFile.parent_path(), ec);
    std::ofstream(mStateFile, std::ios::binary) << j.dump(2);
}

void VillageView::load() {
    std::ifstream in(mStateFile, std::ios::binary);
    if (!in) return;
    auto j = nlohmann::json::parse(in, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return;
    mEnabled = j.value("enabled", false);
    int sim  = j.value("sim", 4);
    mSim     = sim >= 4 && sim <= 12 ? sim : 4;
    if (auto t = j.find("toggles"); t != j.end() && t->is_object()) {
        mToggles.box    = t->value("box", true);
        mToggles.spawn  = t->value("spawn", true);
        mToggles.active = t->value("active", false);
        mToggles.grid   = t->value("grid", false);
        mToggles.golems = t->value("golems", true);
        mToggles.bar    = t->value("bar", true);
    }
}

} // namespace vv
