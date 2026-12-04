#include "game/Commands.h"

#include <cmath>
#include <limits>
#include <string>

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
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

struct SimParams {
    int distance = 4;
};

struct SpeedParams {
    int times = 1;
};

struct SkipParams {
    int minutes = 60;
    int times   = 10;
};

void registerServerCommands(JsonlSink& sink, VillageView& view) {
    auto& command = ll::command::CommandRegistrar::getInstance(false)
                        .getOrCreateCommand("vv", "village-view", CommandPermissionLevel::Any);
    command.overload().text("probe").execute([&sink](::CommandOrigin const& origin, ::CommandOutput& output) {
        runProbe(origin, output, sink);
    });

    command.overload().text("start").execute([&view](::CommandOrigin const&, ::CommandOutput& output) {
        view.setEnabled(true);
        output.success("{}", "[village-view] 显示已打开");
    });
    command.overload().text("stop").execute([&view](::CommandOrigin const&, ::CommandOutput& output) {
        view.setEnabled(false);
        output.success("{}", "[village-view] 显示已关闭");
    });
    command.overload().text("rescan").execute([&view](::CommandOrigin const&, ::CommandOutput& output) {
        view.markDirty();
        output.success("{}", "[village-view] 已重算");
    });
    for (auto name : {"center", "auto"}) {
        command.overload().text(name).execute([](::CommandOrigin const&, ::CommandOutput& output) {
            output.success("{}", "[village-view] 中心是游戏里读到的，不用指定");
        });
    }
    command.overload().text("clear").execute([&view](::CommandOrigin const&, ::CommandOutput& output) {
        output.success("[village-view] 已清空铁傀儡落点 {} 个", view.clearGolems());
    });

    struct Toggle {
        char const* name;
        char const* label;
    };
    static constexpr Toggle toggles[] = {
        {"box",    "村庄盒子(绿)+中心白线"},
        {"spawn",  "刷铁范围(橙)"        },
        {"active", "激活范围(蓝)"        },
        {"grid",   "能刷的格子(星点)"    },
        {"golems", "铁傀儡落点(红)"      },
        {"bar",    "状态栏"              },
    };
    for (auto const& t : toggles) {
        command.overload().text(t.name).execute([&view, t](::CommandOrigin const&, ::CommandOutput& output) {
            auto on = view.toggle(t.name);
            output.success("[village-view] {}：{}", t.label, on && *on ? "开" : "关");
        });
    }
    command.overload().text("all").execute([&view](::CommandOrigin const&, ::CommandOutput& output) {
        view.setAll(true);
        output.success("{}", "[village-view] 全部打开");
    });
    command.overload().text("off").execute([&view](::CommandOrigin const&, ::CommandOutput& output) {
        view.setAll(false);
        output.success("{}", "[village-view] 全部关闭");
    });
    command.overload<SimParams>().text("sim").required("distance").execute(
        [&view](::CommandOrigin const&, ::CommandOutput& output, SimParams const& p) {
            if (p.distance < 4 || p.distance > 12) {
                output.error("{}", "[village-view] 模拟距离要 4～12");
                return;
            }
            view.setSimDistance(p.distance);
            output.success("[village-view] 模拟距离 {}（激活范围 = 盒子向外 {} 格）", p.distance, p.distance * 8);
        }
    );
    command.overload().text("info").execute([&view](::CommandOrigin const& origin, ::CommandOutput& output) {
        auto* entity = origin.getEntity();
        if (!entity || !entity->isPlayer()) {
            output.error("{}", "[village-view] 要由玩家输");
            return;
        }
        for (auto const& line : view.info(*static_cast<::Player*>(entity))) output.success("{}", line);
    });

    // Game speed (12-04): the game's own simulation time scale, so that long tests need less waiting. The rules of a
    // tick are not touched; only how many ticks run per second. A new world always starts at 1.
    view.setSpeed(1);
    view.setSkipTicks(0);
    if (auto mc = ll::service::getMinecraft(false)) mc->setSimTimeScale(1.0f);
    command.overload<SpeedParams>().text("speed").required("times").execute(
        [&view](::CommandOrigin const& origin, ::CommandOutput& output, SpeedParams const& p) {
            if (origin.getPermissionsLevel() < CommandPermissionLevel::GameDirectors) { // changes the whole game: operators only
                output.error("{}", "[village-view] 要管理员权限");
                return;
            }
            if (p.times < 1 || p.times > 100) {
                output.error("{}", "[village-view] 倍数要 1～100");
                return;
            }
            auto mc = ll::service::getMinecraft(false);
            if (!mc) {
                output.error("{}", "[village-view] 读不到游戏");
                return;
            }
            mc->setSimTimeScale(static_cast<float>(p.times));
            view.setSpeed(p.times);
            view.setSkipTicks(0);
            output.success("[village-view] 游戏速度 ×{}", p.times);
        }
    );
    // Fast-forward so many minutes of game time at so many times the speed, then back to 1 by itself.
    command.overload<SkipParams>().text("skip").required("minutes").required("times").execute(
        [&view](::CommandOrigin const& origin, ::CommandOutput& output, SkipParams const& p) {
            if (origin.getPermissionsLevel() < CommandPermissionLevel::GameDirectors) { // changes the whole game: operators only
                output.error("{}", "[village-view] 要管理员权限");
                return;
            }
            if (p.minutes < 1 || p.minutes > 600 || p.times < 2 || p.times > 100) {
                output.error("{}", "[village-view] 分钟数要 1～600，倍数要 2～100");
                return;
            }
            auto mc = ll::service::getMinecraft(false);
            if (!mc) {
                output.error("{}", "[village-view] 读不到游戏");
                return;
            }
            mc->setSimTimeScale(static_cast<float>(p.times));
            view.setSpeed(p.times);
            view.setSkipTicks(static_cast<std::uint64_t>(p.minutes) * 1200);
            output.success("[village-view] 快进 {} 分钟游戏时间（×{}），到了自己回到 1 倍；中途要停输 /vv speed 1", p.minutes, p.times);
        }
    );
}

} // namespace vv
