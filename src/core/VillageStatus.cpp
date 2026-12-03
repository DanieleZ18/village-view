#include "core/VillageStatus.h"

#include <cmath>
#include <format>

namespace vv {

namespace {

bool isVillagerType(std::string const& type) { return type == "minecraft:villager_v2" || type == "minecraft:villager"; }

std::string box3(BlockPos const& a, BlockPos const& b) {
    return std::format("[{},{},{}]~[{},{},{}]", a.x, a.y, a.z, b.x, b.y, b.z);
}

std::string boxR(RealBox const& r) {
    return std::format("[{:g},{:g},{:g}]~[{:g},{:g},{:g}]", r.min.x, r.min.y, r.min.z, r.max.x, r.max.y, r.max.z);
}

int percent(int a, int b) { return b > 0 ? static_cast<int>(std::lround(100.0 * a / b)) : 0; }

} // namespace

VillageStats villageStats(VillageSnapshot const& v, std::uint64_t now) {
    VillageStats s;
    for (auto const& p : v.pois) {
        if (p.kind == static_cast<int>(PoiKind::Bed)) {
            ++s.beds;
            if (p.ownerId) ++s.bedsClaimed;
        } else if (p.kind == static_cast<int>(PoiKind::Jobsite)) {
            ++s.jobsites;
            if (p.ownerId) ++s.jobsitesClaimed;
        } else if (p.kind == static_cast<int>(PoiKind::MeetingArea)) {
            ++s.meetings;
        }
    }
    for (auto const& villager : v.villagers) {
        if (villager.role == static_cast<int>(DwellerRole::Defender) || villager.type == "minecraft:iron_golem") {
            ++s.defenders;
            continue;
        }
        if (!villager.loaded) {
            ++s.unloaded;
            continue;
        }
        if (!isVillagerType(villager.type)) continue;
        if (villager.baby) {
            ++s.babies;
            continue;
        }
        ++s.adults;
        if (villager.variant == kNitwitVariant) {
            ++s.nitwits;
        } else if (villager.variant > 0) {
            ++s.employed;
        }
        if (villager.lastWorkTick && now >= *villager.lastWorkTick && now - *villager.lastWorkTick < kDayTicks) ++s.worked;
    }
    return s;
}

Conditions evaluateConditions(VillageStats const& s) {
    Conditions c;
    c.hasBeds     = s.beds >= 20;
    c.hasAdults   = s.adults >= 10;
    c.notOverBeds = s.adults <= s.beds;
    c.workRatio   = s.adults > 0 && s.worked * 4 >= s.adults * 3;
    c.allOk       = c.hasBeds && c.hasAdults && c.notOverBeds && c.workRatio;
    if (!c.hasBeds) c.missing.push_back(std::format("床<20({})", s.beds));
    if (!c.hasAdults) c.missing.push_back(std::format("成年<10({})", s.adults));
    if (!c.notOverBeds) c.missing.push_back(std::format("村民>床({}>{})", s.adults, s.beds));
    if (s.adults > 0 && !c.workRatio) c.missing.push_back(std::format("上班<75％({}/{})", s.worked, s.adults));
    return c;
}

std::string formatActionBar(VillageStats const& s, Conditions const& c, bool activated, int spawnable) {
    std::string nitwit = s.nitwits > 0 ? std::format("(傻{})", s.nitwits) : std::string();
    return std::format(
        "读到：床{}/认{} 成{}{} 上班{}/{}≈{}% {} | {} | {} | 傀儡{} | 中心:§a读到§r",
        s.beds,
        s.bedsClaimed,
        s.adults,
        nitwit,
        s.worked,
        s.adults,
        percent(s.worked, s.adults),
        c.allOk ? "§a✓够§r" : "§c✗差§r",
        activated ? "§a激活§r" : "§c未激活§r",
        spawnable > 0 ? std::format("位{}", spawnable) : std::string("§c位0!§r"),
        s.defenders // golems on the village's list: the golem places in use (12-03)
    );
}

std::vector<std::string> formatInfo(InfoInput const& in) {
    std::vector<std::string> lines;
    lines.push_back("§6=== 村庄显示（游戏里读到的）===");
    if (!in.village) {
        lines.push_back("附近没有村庄");
        return lines;
    }
    auto const& s = in.stats;
    lines.push_back(std::format(
        "村庄 {}  边界 {}  中心(取整) ({},{},{})",
        in.village->id.substr(0, 8),
        boxR(in.village->bounds),
        in.center.x,
        in.center.y,
        in.center.z
    ));
    lines.push_back(std::format(
        "刷铁范围(17×13×17 脚) {}  能刷的格子 {}{}",
        box3(in.spawn.min, in.spawn.max),
        in.spawnable,
        in.spawnable == 0 ? " §c(一格也没有)§r" : ""
    ));
    lines.push_back(std::format("激活范围(模拟{}) {}  当前 {}", in.simDistance, boxR(in.active), in.activated ? "§a激活§r" : "§c未激活§r"));
    lines.push_back(std::format(
        "床 {} 张(认领 {}) | 工作站点 {} 个(认领 {}) | 聚集点 {} 个",
        s.beds,
        s.bedsClaimed,
        s.jobsites,
        s.jobsitesClaimed,
        s.meetings
    ));
    lines.push_back(std::format(
        "村民 成年 {}(有职业 {}，傻子 {}) | 小孩 {} | 没加载 {} | 铁傀儡 {}",
        s.adults,
        s.employed,
        s.nitwits,
        s.babies,
        s.unloaded,
        s.defenders
    ));
    lines.push_back(std::format("过去一天上过班 {}/{}（{}％，要 75％）", s.worked, s.adults, percent(s.worked, s.adults)));
    std::string missing;
    for (auto const& m : in.cond.missing) missing += (missing.empty() ? "" : "、") + m;
    lines.push_back(in.cond.allOk ? std::string("条件 §a✓ 满足§r") : "条件 §c✗ " + missing + "§r");
    lines.push_back(std::format("铁傀儡落点 {} 只(最多记 32 只)", in.recentGolems.size()));
    if (!in.recentGolems.empty()) {
        std::string recent;
        auto        first = in.recentGolems.size() > 5 ? in.recentGolems.size() - 5 : 0;
        for (auto i = first; i < in.recentGolems.size(); ++i) {
            auto const& g = in.recentGolems[i];
            recent += std::format("({},{},{}) ", g.x, g.y, g.z);
        }
        lines.push_back("最近落点 " + recent);
    }
    return lines;
}

} // namespace vv
