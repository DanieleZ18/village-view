#include "game/Commands.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>
#include <string>

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/command/runtime/ParamKind.h"
#include "ll/api/command/runtime/RuntimeCommand.h"
#include "ll/api/command/runtime/RuntimeOverload.h"
#include "ll/api/service/Bedrock.h"

#include "mc/legacy/ActorUniqueID.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/Minecraft.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"

#include "game/BlockProbe.h"
#include "game/VillageReader.h"

namespace vv {

namespace {

std::string pos3(BlockPos const& p) { return fmt::format("({},{},{})", p.x, p.y, p.z); }

std::string shortItem(nlohmann::json const& item) {
    if (item.is_null()) return "无";
    std::string id = item.value("id", std::string("?"));
    if (id.starts_with("minecraft:")) id = id.substr(10);
    return fmt::format("{}x{}", id, item.value("count", 0));
}

Vec3 centerOf(VillageSnapshot const& v) {
    return {(v.bounds.min.x + v.bounds.max.x) / 2, (v.bounds.min.y + v.bounds.max.y) / 2, (v.bounds.min.z + v.bounds.max.z) / 2};
}

void runProbe(::CommandOrigin const& origin, ::CommandOutput& output, JsonlSink& sink) {
    auto* dimension = origin.getDimension();
    auto  level     = ll::service::getLevel();
    if (!dimension || !level) {
        output.error("{}", "读不到：没有维度或世界");
        return;
    }
    auto here     = origin.getWorldPosition();
    auto tick     = currentTick(*level);
    auto villages = readVillages(*dimension, *level);

    nlohmann::json record = {
        {"t",        tick                                     },
        {"kind",     "probe"                                  },
        {"player",   nlohmann::json::array({here.x, here.y, here.z})},
        {"villages", nlohmann::json::array()                  },
    };
    for (auto const& v : villages) record["villages"].push_back(toJson(v));

    output.success("[village-view] 探测 第{}刻 村庄{}个", tick, villages.size());
    if (villages.empty()) {
        output.success("{}", "附近没有村庄");
        sink.write("probe", record);
        return;
    }

    std::size_t best  = 0;
    double      bestD = std::numeric_limits<double>::max();
    for (std::size_t i = 0; i < villages.size(); ++i) {
        auto   c = centerOf(villages[i]);
        double d = std::hypot(c.x - here.x, c.y - here.y, c.z - here.z);
        if (d < bestD) {
            bestD = d;
            best  = i;
        }
    }
    auto const& v = villages[best];
    auto        c = centerOf(v);
    output.success(
        "最近的村 {} 边界 ({:.1f},{:.1f},{:.1f})~({:.1f},{:.1f},{:.1f}) 盒子中心 ({:.1f},{:.1f},{:.1f}) 取整 ({},{},{})",
        v.id.substr(0, 8),
        v.bounds.min.x,
        v.bounds.min.y,
        v.bounds.min.z,
        v.bounds.max.x,
        v.bounds.max.y,
        v.bounds.max.z,
        c.x,
        c.y,
        c.z,
        static_cast<int>(std::floor(c.x)),
        static_cast<int>(std::floor(c.y)),
        static_cast<int>(std::floor(c.z))
    );

    BlockPos centerBlock{static_cast<int>(std::floor(c.x)), static_cast<int>(std::floor(c.y)), static_cast<int>(std::floor(c.z))};
    auto     head = bedHeadAt(dimension->getBlockSourceFromMainChunkSource(), centerBlock);
    output.success("中心那格 {}", head ? (*head ? "床头" : "床脚") : "不是床");
    record["centerBed"] = head ? nlohmann::json(*head ? "head" : "foot") : nlohmann::json();

    int total[3] = {0, 0, 0}, claimed[3] = {0, 0, 0};
    for (auto const& p : v.pois) {
        if (p.kind < 0 || p.kind > 2) continue;
        ++total[p.kind];
        if (p.ownerId) ++claimed[p.kind];
    }
    output.success("床{}张（认领{}） 聚集点{}个（认领{}） 工作站点{}个（认领{}）", total[0], claimed[0], total[1], claimed[1], total[2], claimed[2]);

    bool anyWork = false, anySchedule = false;
    int  shown   = 0;
    for (auto const& villager : v.villagers) {
        if (villager.lastWorkTick) anyWork = true;
        if (villager.scheduleIndex) anySchedule = true;
        if (++shown > 12) continue;
        output.success(
            "村民 {} {} 床{} 工作站点{} 日程{} 上班{}",
            villager.id,
            villager.loaded ? pos3({static_cast<int>(std::floor(villager.pos.x)), static_cast<int>(std::floor(villager.pos.y)), static_cast<int>(std::floor(villager.pos.z))})
                            : std::string("没加载"),
            villager.bed ? pos3(*villager.bed) : std::string("无"),
            villager.jobsite ? pos3(*villager.jobsite) : std::string("无"),
            villager.scheduleIndex ? std::to_string(*villager.scheduleIndex) : std::string("读不到"),
            villager.lastWorkTick ? fmt::format("{}刻前", tick - *villager.lastWorkTick) : std::string("没有记录")
        );
    }
    if (shown > 12) output.success("村民共{}个，只列了12个", shown);

    // Trades: the first loaded villager that has a jobsite, else the first loaded one.
    std::optional<std::int64_t> pick;
    for (auto const& villager : v.villagers) {
        if (villager.loaded && villager.jobsite) {
            pick = villager.id;
            break;
        }
    }
    if (!pick) {
        for (auto const& villager : v.villagers) {
            if (villager.loaded) {
                pick = villager.id;
                break;
            }
        }
    }
    std::string tradeState = "读不到";
    if (pick) {
        if (auto* actor = level->fetchEntity(::ActorUniqueID{*pick}, false)) {
            auto trades     = readTrades(*actor);
            record["trades"] = {
                {"villager", *pick },
                {"table",    trades},
            };
            if (trades.is_null()) {
                output.success("村民 {} 交易 读不到", *pick);
            } else if (trades["recipes"].empty()) {
                tradeState = "还没生成";
                output.success("村民 {} 交易 还没生成", *pick);
            } else {
                tradeState = "读到";
                int i      = 0;
                for (auto const& r : trades["recipes"]) {
                    if (++i > 8) break;
                    output.success(
                        "交易{} 收{}{} 给{} 已用{}/{} 需求{} 乘数{:.2f}",
                        i,
                        shortItem(r["buyA"]),
                        r["buyB"].is_null() ? std::string() : "+" + shortItem(r["buyB"]),
                        shortItem(r["sell"]),
                        r.value("uses", 0),
                        r.value("maxUses", 0),
                        r.value("demand", 0),
                        r.value("multA", 0.0)
                    );
                }
            }
        }
    }

    output.success(
        "中心 读到(按盒子) | 认领 读到 | 上班记录 {} | 在干什么 {} | 交易 {} | 铁傀儡出生 记录中 | 尝试次数 读不到",
        anyWork ? "读到" : "没有记录",
        anySchedule ? "部分(日程序号)" : "读不到",
        tradeState
    );
    sink.write("probe", record);
}

} // namespace

namespace {

// Game speed (12-04): the game's own simulation time scale, so that long tests need less waiting. The rules of a tick are
// not touched; only how many ticks run per second.
void runSetting(std::string const& name, std::optional<int> a, std::optional<int> b, VillageView& view, ::CommandOrigin const& origin,
                ::CommandOutput& output) {
    if (name == "sim") {
        if (!a) return output.error("{}", "[village-view] 要写模拟距离，比如 vv sim 4");
        if (*a < 4 || *a > 12) return output.error("{}", "[village-view] 模拟距离要 4～12");
        view.setSimDistance(*a);
        output.success("[village-view] 模拟距离 {}，激活范围是盒子外 {} 格", *a, *a * 8);
        return;
    }
    if (origin.getPermissionsLevel() < CommandPermissionLevel::GameDirectors) { // changes the whole game: operators only
        return output.error("{}", "[village-view] 要管理员权限");
    }
    auto mc = ll::service::getMinecraft(false);
    if (name == "speed") {
        if (!a) return output.error("{}", "[village-view] 要写倍数，比如 vv speed 10");
        if (*a < 1 || *a > 100) return output.error("{}", "[village-view] 倍数要 1～100");
        if (!mc) return output.error("{}", "[village-view] 读不到游戏");
        mc->setSimTimeScale(static_cast<float>(*a));
        view.setSpeed(*a);
        view.setSkipTicks(0);
        output.success("[village-view] 游戏速度 ×{}", *a);
        return;
    }
    // skip: fast-forward so many minutes of game time at so many times the speed, then back to 1 by itself.
    if (!a || !b) return output.error("{}", "[village-view] 要写分钟数和倍数，比如 vv skip 60 10");
    if (*a < 1 || *a > 600 || *b < 2 || *b > 100) return output.error("{}", "[village-view] 分钟数要 1～600，倍数要 2～100");
    if (!mc) return output.error("{}", "[village-view] 读不到游戏");
    mc->setSimTimeScale(static_cast<float>(*b));
    view.setSpeed(*b);
    view.setSkipTicks(static_cast<std::uint64_t>(*a) * 1200);
    output.success("[village-view] 快进 {} 分钟（×{}）", *a, *b);
}

struct Toggle {
    char const* name;
    char const* label;
};
constexpr Toggle kToggles[] = {
    {"box",    "村庄盒子(绿)+中心白线"},
    {"spawn",  "刷铁范围(橙)"        },
    {"active", "激活范围(蓝)"        },
    {"grid",   "能刷的格子(星点)"    },
    {"golems", "铁傀儡落点(红)"      },
    {"bar",    "状态栏"              },
};

void runName(std::string const& name, JsonlSink& sink, VillageView& view, ::CommandOrigin const& origin, ::CommandOutput& output) {
    if (name == "probe") return runProbe(origin, output, sink);
    if (name == "start") {
        view.setEnabled(true);
        return output.success("{}", "[village-view] 显示已打开");
    }
    if (name == "stop") {
        view.setEnabled(false);
        return output.success("{}", "[village-view] 显示已关闭");
    }
    if (name == "rescan") {
        view.markDirty();
        return output.success("{}", "[village-view] 已重算");
    }
    if (name == "center" || name == "auto") return output.success("{}", "[village-view] 中心是游戏里读到的，不用指定");
    if (name == "clear") return output.success("[village-view] 已清空铁傀儡落点 {} 个", view.clearGolems());
    for (auto const& t : kToggles) {
        if (name != t.name) continue;
        auto on = view.toggle(t.name);
        return output.success("[village-view] {}：{}", t.label, on && *on ? "开" : "关");
    }
    if (name == "all") {
        view.setAll(true);
        return output.success("{}", "[village-view] 全部打开");
    }
    if (name == "off") {
        view.setAll(false);
        return output.success("{}", "[village-view] 全部关闭");
    }
    if (name == "info") {
        auto* entity = origin.getEntity();
        if (!entity || !entity->isPlayer()) return output.error("{}", "[village-view] 要由玩家输");
        for (auto const& line : view.info(*static_cast<::Player*>(entity))) output.success("{}", line);
        return;
    }
    output.error("[village-view] 不认识：{}", name);
}

// The enum value the player picked; the name is matched against the list again, the index is only a fallback.
std::string enumName(ll::command::RuntimeCommand const& self, char const* param, std::vector<std::string> const& names) {
    auto const& p = self[param];
    if (!p.hold(ll::command::ParamKind::Enum)) return {};
    auto const& e = p.get<ll::command::ParamKind::Enum>();
    if (std::find(names.begin(), names.end(), e.name) != names.end()) return e.name;
    return e.index < names.size() ? names[e.index] : e.name;
}

std::optional<int> intParam(ll::command::RuntimeCommand const& self, char const* param) {
    auto const& p = self[param];
    if (!p.hold(ll::command::ParamKind::Int)) return std::nullopt;
    return p.get<ll::command::ParamKind::Int>();
}

void addEnum(ll::command::CommandRegistrar& registrar, char const* enumName, std::vector<std::string> const& names) {
    std::vector<std::pair<std::string, std::uint64_t>> values;
    for (auto const& n : names) values.emplace_back(n, values.size());
    registrar.tryRegisterRuntimeEnum(enumName, values); // already there (another world this session): same values
}

} // namespace

void registerServerCommands(JsonlSink& sink, VillageView& view) {
    auto& registrar = ll::command::CommandRegistrar::getInstance(false);
    auto& command   = registrar.getOrCreateCommand("vv", "village-view", CommandPermissionLevel::Any);

    // 12-05 second trial: one overload per word made the client list every line whatever was typed. Two enum parameters
    // instead, like /gamerule's: the client offers only the words that start with what is typed. The three that take
    // numbers (sim, speed, skip) are their own enum, followed by the numbers.
    static std::vector<std::string> const names{"probe", "start", "stop", "rescan", "center", "auto", "clear", "box", "spawn",
                                                "active", "grid", "golems", "bar", "all", "off", "info"};
    static std::vector<std::string> const settings{"sim", "speed", "skip"};
    addEnum(registrar, "VvName", names);
    addEnum(registrar, "VvSetting", settings);
    command.runtimeOverload()
        .required("name", ll::command::ParamKind::Enum, "VvName")
        .execute([&sink, &view](::CommandOrigin const& origin, ::CommandOutput& output, ll::command::RuntimeCommand const& self) {
            runName(enumName(self, "name", names), sink, view, origin, output);
        });
    command.runtimeOverload()
        .required("setting", ll::command::ParamKind::Enum, "VvSetting")
        .required("number", ll::command::ParamKind::Int)
        .optional("times", ll::command::ParamKind::Int)
        .execute([&view](::CommandOrigin const& origin, ::CommandOutput& output, ll::command::RuntimeCommand const& self) {
            runSetting(enumName(self, "setting", settings), intParam(self, "number"), intParam(self, "times"), view, origin, output);
        });

    // A new world always starts at 1.
    view.setSpeed(1);
    view.setSkipTicks(0);
    if (auto mc = ll::service::getMinecraft(false)) mc->setSimTimeScale(1.0f);
}

} // namespace vv
