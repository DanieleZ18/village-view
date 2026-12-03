#include "sites/IfdLogic.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <set>
#include <tuple>

#include "core/VillageChanges.h"
#include "sites/IfdData.h"

namespace vv::ifd {

namespace {

constexpr int P  = data::kP;
constexpr int TX = data::kTX, TZ = data::kTZ;

constexpr int ZONE_H = 48, ZONE_V = 24; // main tower: golems within this of the counter's origin
constexpr int SCAN_H = 16, SCAN_V = 10; // main tower: containers within this

constexpr char const* GOLEM    = "minecraft:iron_golem";
constexpr char const* VILLAGER = "minecraft:villager_v2";

constexpr int           AUTO_N = 25;
constexpr std::uint64_t AUTO_MAX = 20 * 60 * 20, SETTLE = 10 * 20, FIRST_WAIT = 25 * 60 * 20, FIRE_GIVEUP = 180 * 20;
constexpr int           SHIFTS[] = {0, 10000};
constexpr int           LEAD     = 300; // ticks before a work shift starts

char const* const PIT_LABEL[] = {"下半砖", "整块石砖", "打开的栅栏门", "营火（不放岩浆）", "岩浆块（不放岩浆）"};

bool in(double v, double lo, double hi) { return v >= lo && v < hi; }

bool inR1(Vec3 const& l) { return in(l.x, 2982, 3042) && in(l.z, -6, 6) && in(l.y, 270, 300); }
bool inR3(Vec3 const& l) { return in(l.x, 2970, 3030) && in(l.z, 145, 175) && in(l.y, 270, 300); }
bool inT(Vec3 const& l) { return in(l.x, TX - 18, TX + 19) && in(l.z, TZ - 15, TZ + 16) && in(l.y, 276, 298); }

// Near a site (main.js NEAR): the player has to be here for the site's chunks to be loaded.
bool near(std::optional<Vec3> const& l, std::string_view zone) {
    if (zone == "t8") return l && in(l->x, 2960, 3160) && in(l->y, 250, 340) && in(l->z, -200, -120);
    if (!l || !in(l->x, 2960, 3040) || !in(l->y, 250, 340)) return false;
    if (zone == "r1") return in(l->z, -40, 40);
    if (zone == "r2") return in(l->z, 40, 120);
    if (zone == "r3") return in(l->z, 120, 200);
    if (zone == "r4") return in(l->z, 200, 280);
    return in(l->z, -200, -120);
}

data::Zone const* zoneOf(std::string_view z) {
    if (z == "r1") return &data::kZone_r1;
    if (z == "r2") return &data::kZone_r2;
    if (z == "r3") return &data::kZone_r3;
    if (z == "r4") return &data::kZone_r4;
    if (z == "t") return &data::kZone_t;
    if (z == "t8") return &data::kZone_t8;
    return nullptr;
}

data::Go const* goOf(std::string_view z) {
    if (z == "r1") return &data::kGo_r1;
    if (z == "r2") return &data::kGo_r2;
    if (z == "r3") return &data::kGo_r3;
    if (z == "r4") return &data::kGo_r4;
    if (z == "t") return &data::kGo_t;
    if (z == "t_top") return &data::kGo_t_top;
    if (z == "t8") return &data::kGo_t8;
    return nullptr;
}

// T8: the golem moves out from the village box's east edge by these many blocks, one step every 40 seconds.
constexpr int           T8_STEPS[] = {0, 8, 16, 24, 32, 40, 48, 56, 64};
constexpr std::uint64_t T8_EVERY   = 40 * 20;
constexpr std::uint64_t T8_JOIN    = 10 * 20; // a golem not on the list this long after capture never joined it

int sizeIndex(int size) {
    for (int i = 0; i < static_cast<int>(std::size(data::kSizes)); ++i) {
        if (data::kSizes[i] == size) return i;
    }
    return 0;
}

std::span<std::string_view const> platFor(int size) { return data::kPlat[sizeIndex(size)]; }
std::span<std::string_view const> killFor(std::string const& kill) {
    return kill == "fire" ? std::span<std::string_view const>(data::kKillFire) : std::span<std::string_view const>(data::kKillLava);
}

int nearestPit(Vec3 const& l) {
    int best = 0;
    for (int i = 1; i < 5; ++i) {
        if (std::abs(data::kR1Pits[i].x + 0.5 - l.x) < std::abs(data::kR1Pits[best].x + 0.5 - l.x)) best = i;
    }
    return best;
}

std::string platName(int size, bool wet) {
    return wet ? std::format("{}×{} 带水{}", size, size, size == 19 ? "（你那座）" : "") : std::format("{}×{} 不带水", size, size);
}

std::string join(std::vector<std::string> const& parts, std::string const& sep) {
    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) out += sep;
        out += parts[i];
    }
    return out;
}

double dist(Vec3 const& a, double const (&b)[3]) { return std::hypot(a.x - b[0], a.y - b[1], a.z - b[2]); }

std::string planName(char which) {
    if (which == 'a') return "T4、T6：村民 30→20→10，岩浆和营火，约一个半小时";
    if (which == 'b') return "T5：平台九档（你那座带水、19 到 5 不带水），约两个半小时";
    return "T7：拆掉中心床，看刷的范围挪到哪，约 15 分钟；拆了测试村就回不去了";
}

} // namespace

std::vector<std::string> const& Sites::names() {
    static std::vector<std::string> const list = [] {
        std::vector<std::string> v{
            "help",      "sun",       "weather_on", "count_start", "count_show", "count_stop", "count_rescan",
            "go_r1",     "go_r2",     "go_r3",      "go_t",        "go_t_top",   "back",       "r1_build",
            "r1_drop",   "r1_check",  "r1_clear",   "r2_build",    "r2_water",   "r2_clear",   "r3_build",
            "r3_drop",   "r3_status", "r3_clear",   "t_build",     "t_clear",    "t_v30",      "t_v20",
            "t_v10",     "t_work",    "t_start",    "t_stop",      "t_show",     "t_real",     "t_instant",
            "t_wet",     "t_lava",    "t_fire",     "t_auto_a",    "t_auto_b",   "t_auto_c",   "t_auto_stop",
            "t_maps",    "t_forget",  "go_r4",      "r4_build",    "r4_clear",   "go_t8",      "t8_build",
            "t8_start",  "t8_stop",   "t8_clear",
        };
        for (int s : data::kSizes) v.push_back(std::format("t_p{}", s));
        return v;
    }();
    return list;
}

Sites::Sites(World& world) : mW(world) { r1Reset(); }

// ---------- helpers ----------

bool Sites::cmd(std::string const& c) {
    if (mW.run(c)) return true;
    say("指令失败：" + c);
    return false;
}

int Sites::runAll(std::span<std::string_view const> list) {
    int bad = 0;
    for (auto c : list) {
        if (!mW.run(std::string(c))) ++bad;
    }
    if (!list.empty() && bad == static_cast<int>(list.size())) {
        say(std::format("{} 条指令全失败了：人在测试村旁边吗（区块没加载放不了方块）", bad));
    }
    return bad;
}

void Sites::runQuiet(std::span<std::string_view const> list) {
    for (auto c : list) mW.run(std::string(c));
}

void Sites::after(std::uint64_t ticks, std::function<void()> fn) { mTimers.emplace(now() + std::max<std::uint64_t>(1, ticks), std::move(fn)); }

std::optional<Vec3> Sites::where(std::optional<Vec3> source) const { return source ? source : mW.player(); }

bool Sites::inZone(std::optional<Vec3> source, char const* zone) const {
    auto l = where(source);
    auto z = zoneOf(zone);
    if (!l || !z) return false;
    return in(l->x, z->x, z->x + z->dx + 1) && in(l->y, z->y, z->y + z->dy + 1) && in(l->z, z->z, z->z + z->dz + 1);
}

bool Sites::watchesItems() const {
    for (auto const& [id, tag] : mTags) {
        if (tag.where.starts_with("R1")) return true;
    }
    return mR1LastDeath && now() - mR1LastDeath < 100;
}

bool Sites::knows(std::int64_t id) const { return mTags.contains(id); }

// ---------- main tower counter ----------

bool Sites::inMain(Vec3 const& l) const {
    auto const& o = mC.origin;
    return o && std::abs(l.x - o->x) <= ZONE_H && std::abs(l.z - o->z) <= ZONE_H && std::abs(l.y - o->y) <= ZONE_V;
}

void Sites::scanBoxes() {
    auto const& o = *mC.origin;
    mBoxes = mW.containers({
        {o.x - SCAN_H, o.y - SCAN_V, o.z - SCAN_H},
        {o.x + SCAN_H, o.y + SCAN_V, o.z + SCAN_H}
    });
}

ContainerSum Sites::readBoxes() const {
    std::vector<ContainerRow> rows;
    for (auto const& p : mBoxes) {
        if (auto r = mW.container(p)) rows.push_back({p, *r});
    }
    return sumContainers(rows);
}

void Sites::countStart(std::optional<Vec3> src) {
    auto p = where(src);
    if (!p) return say("找不到玩家");
    mC        = Counter{};
    mC.on     = true;
    mC.origin = BlockPos{static_cast<int>(std::floor(p->x)), static_cast<int>(std::floor(p->y)), static_cast<int>(std::floor(p->z))};
    mC.t0     = now();
    std::erase_if(mTags, [](auto const& kv) { return kv.second.where == "main"; });
    // Golems already there when counting starts: their deaths count as burned, but not as spawned.
    Vec3 o{static_cast<double>(mC.origin->x), static_cast<double>(mC.origin->y), static_cast<double>(mC.origin->z)};
    for (auto const& e : mW.entities(GOLEM, o, ZONE_H + ZONE_V)) {
        if (inMain(e.pos)) mTags[e.id] = {"main", std::nullopt, std::nullopt};
    }
    say(std::format("开始计数：原点 ({}, {}, {})。正在扫附近的箱子……", mC.origin->x, mC.origin->y, mC.origin->z));
    scanBoxes();
    auto s       = readBoxes();
    mC.baseIron  = mC.nowIron = s.iron;
    mC.basePoppy = mC.nowPoppy = s.poppy;
    say(std::format("扫到 {} 个箱子、木桶、漏斗，里面现在有铁锭 {}、虞美人 {}（从这里往上算多了几个）。挂机别退出存档。", s.n, s.iron, s.poppy));
    board(true);
}

void Sites::board(bool force) {
    if (!mC.origin && !mSeg && !mAuto && !force) return;
    if (!mBoardReady) {
        mW.run("scoreboard objectives remove ifd");
        if (!mW.run("scoreboard objectives add ifd dummy \"刷铁塔\"")) return;
        mW.run("scoreboard objectives setdisplay sidebar ifd");
        mBoardReady = true;
        mBoardRows.clear();
    }
    std::vector<std::pair<std::string, int>> rows;
    if (mC.origin) {
        double s = static_cast<double>(elapsedTicks(mC, now())) / 20;
        rows.emplace_back("挂了(分)", static_cast<int>(std::floor(s / 60)));
        rows.emplace_back("刷出", mC.spawned);
        rows.emplace_back("烧掉", mC.died);
        rows.emplace_back("猫", mC.cats);
        rows.emplace_back("铁锭+", mC.nowIron - mC.baseIron);
        Vec3 o{static_cast<double>(mC.origin->x), static_cast<double>(mC.origin->y), static_cast<double>(mC.origin->z)};
        int  onField = 0;
        for (auto const& e : mW.entities(GOLEM, o, ZONE_H + ZONE_V)) {
            if (inMain(e.pos)) ++onField;
        }
        rows.emplace_back("场上", onField);
        if (s >= 300) rows.emplace_back("每小时铁锭", static_cast<int>(jsRound((mC.nowIron - mC.baseIron) * 3600 / s)));
        if (mC.first) rows.emplace_back("第一只(秒)", static_cast<int>(jsRound(static_cast<double>(*mC.first - mC.t0) / 20)));
    }
    if (mSeg) {
        double s = segSec(*mSeg, now());
        rows.emplace_back("测试村·分", static_cast<int>(std::floor(s / 60)));
        rows.emplace_back("测试村·刷出", mSeg->spawned);
        if (s >= 300) rows.emplace_back("测试村·每小时", static_cast<int>(jsRound(mSeg->spawned * 3600 / s)));
    }
    if (mAuto) {
        rows.emplace_back("自动·第几段", static_cast<int>(mAuto->i) + 1);
        rows.emplace_back("自动·共几段", static_cast<int>(mAuto->list.size()));
    }
    for (auto it = mBoardRows.begin(); it != mBoardRows.end();) {
        bool keep = std::any_of(rows.begin(), rows.end(), [&](auto const& r) { return r.first == it->first; });
        if (keep) {
            ++it;
            continue;
        }
        mW.run(std::format("scoreboard players reset \"{}\" ifd", it->first));
        it = mBoardRows.erase(it);
    }
    for (auto const& [k, v] : rows) {
        auto cur = mBoardRows.find(k);
        if (!force && cur != mBoardRows.end() && cur->second == v) continue;
        if (mW.run(std::format("scoreboard players set \"{}\" ifd {}", k, v))) mBoardRows[k] = v;
    }
}

// ---------- R1: one golem into each of the five pits ----------

void Sites::r1Reset() {
    for (int i = 0; i < 5; ++i) {
        mR1Died[i] = 0;
        mR1Kt[i].clear();
        mR1Items[i].clear();
    }
}

void Sites::trackSummoned(Vec3 const& at, std::string const& whereTag) {
    for (auto const& e : mW.entities(GOLEM, at, 2.0)) {
        if (!mTags.contains(e.id)) mTags[e.id] = {whereTag, now(), std::nullopt};
    }
}

void Sites::r1Drop(std::optional<Vec3> src) {
    if (!near(where(src), "r1")) return say("人不在 R1 旁边：先输 /ifd go_r1，等 3 秒再输这条");
    for (int i = 0; i < 5; ++i) {
        auto const& pit = data::kR1Pits[i];
        Vec3        at{pit.x + 0.5, static_cast<double>(P + 1), 0.5};
        if (!mW.run(std::format("summon iron_golem {} {} {}", at.x, at.y, at.z))) {
            say(std::format("{}：召唤失败", PIT_LABEL[i]));
            continue;
        }
        trackSummoned(at, std::string("R1") + pit.key);
    }
    say("五个坑各丢了一只。岩浆的十几秒、营火和岩浆块要久一些；都死了再丢下一轮，丢够 5 轮输 /ifd r1_check");
}

void Sites::r1Check() {
    std::vector<std::string> out;
    for (int i = 0; i < 5; ++i) {
        auto const&           pit = data::kR1Pits[i];
        std::vector<BlockPos> locs{
            {pit.x, pit.chestY, data::kR1Z}
        };
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dz = -1; dz <= 1; ++dz) locs.push_back({pit.x + dx, pit.chestY + 1, dz});
        }
        std::vector<ContainerRow> rows;
        for (auto const& l : locs) {
            if (auto r = mW.container(l)) rows.push_back({l, *r});
        }
        auto s   = sumContainers(rows);
        int  n   = mR1Died[i];
        auto per = n ? std::format("，平均每只 {} 个", round1(static_cast<double>(s.iron) / n)) : std::string();
        auto const& kt = mR1Kt[i];
        auto kts = kt.empty() ? std::string()
                              : std::format("，从出生到死平均 {} 秒（最慢 {}）", avg(kt), *std::max_element(kt.begin(), kt.end()));
        auto const& ys = mR1Items[i];
        std::string yInfo;
        if (!ys.empty()) {
            auto inLava = std::count_if(ys.begin(), ys.end(), [](double y) { return y >= P - 1; });
            yInfo       = std::format(
                "；掉落物出生的高度 {:.2f}～{:.2f}（{} 个，其中 {} 个在 {} 及以上）",
                *std::min_element(ys.begin(), ys.end()),
                *std::max_element(ys.begin(), ys.end()),
                ys.size(),
                inLava,
                P - 1
            );
        }
        out.push_back(std::format("{}：死了 {} 只{}，箱子和漏斗里铁锭 {}、虞美人 {}{}{}", PIT_LABEL[i], n, kts, s.iron, s.poppy, per, yInfo));
    }
    say("R1 结果｜" + join(out, "｜"));
}

// ---------- R3: three golems into each hole, timed ----------

void Sites::r3Drop(std::optional<Vec3> src) {
    if (!near(where(src), "r3")) return say("人不在 R3 旁边：先输 /ifd go_r3，等 3 秒再输这条");
    ++mR3Round;
    mR3T0 = now();
    mR3Res3.clear();
    mR3Res4.clear();
    mR3Reported = false;
    auto drop   = [&](std::span<data::Cell const> spots, std::string const& side) {
        for (auto const& c : spots) {
            Vec3 at{c.x + 0.5, static_cast<double>(P + 1), c.z + 0.5};
            if (!mW.run(std::format("summon iron_golem {} {} {}", at.x, at.y, at.z))) {
                say(std::format("{}：召唤失败", side));
                continue;
            }
            trackSummoned(at, "R3 " + side);
        }
    };
    drop(data::kR3Spots3, "3×3");
    drop(data::kR3Spots4, "4×4");
    say(std::format("第 {} 轮：两边各丢了 3 只，开始计时。全部烧死会自动报结果，卡住的话 90 秒后报", mR3Round));
}

void Sites::r3Report(bool timeout) {
    if (mR3Reported) return;
    mR3Reported = true;
    auto part   = [](std::string const& side, std::vector<double> t) {
        std::sort(t.begin(), t.end());
        int         stuck = 3 - static_cast<int>(t.size());
        std::string head;
        if (t.empty()) {
            head = side + "：一只没死";
        } else {
            std::vector<std::string> nums;
            for (double v : t) nums.push_back(std::format("{}", v));
            head = std::format("{}：{} 秒（平均 {}，最慢 {}）", side, join(nums, "、"), avg(t), t.back());
        }
        return head + (stuck > 0 ? std::format("，还有 {} 只没掉下去", stuck) : std::string());
    };
    say(std::format("R3 第 {} 轮{}｜{}｜{}", mR3Round, timeout ? "（90 秒到了）" : "", part("3×3", mR3Res3), part("4×4", mR3Res4)));
}

void Sites::r3Status() {
    if (!mR3Round) return say("R3 还没丢过：先 r3_build，再 r3_drop");
    auto left = [&](std::string const& side) {
        return std::count_if(mTags.begin(), mTags.end(), [&](auto const& kv) { return kv.second.where == "R3 " + side; });
    };
    say(std::format(
        "R3 第 {} 轮，过了 {}｜3×3 已烧死 {} 只、场上 {} 只｜4×4 已烧死 {} 只、场上 {} 只",
        mR3Round,
        fmtDur(static_cast<double>(now() - mR3T0) / 20),
        mR3Res3.size(),
        left("3×3"),
        mR3Res4.size(),
        left("4×4")
    ));
}

// ---------- test village ----------

bool Sites::podHas(int i) const {
    auto const& p = data::kPods[i];
    return !mW.entities(VILLAGER, {p.x + 0.5, static_cast<double>(data::kPodY), p.z + 0.5}, 1.2).empty();
}

int Sites::tVillagers() const {
    int n = 0;
    for (int i = 0; i < static_cast<int>(std::size(data::kPods)); ++i) n += podHas(i) ? 1 : 0;
    return n;
}

std::string Sites::tLabel() const {
    char const* kill = mInstant ? "一刷出来就清掉" : mKill == "fire" ? "水推到营火上烧" : "水推进岩浆";
    return std::format("村民 {}｜平台 {}｜{}", tVillagers(), platName(2 * mPlat + 1, mWet), kill);
}

// From the pods far from the centre; the brewing stand goes back to glass, the beds stay.
void Sites::removeVillagers(int n) {
    int  count = static_cast<int>(std::size(data::kPods));
    std::vector<bool> occ(count);
    int  have = 0;
    for (int i = 0; i < count; ++i) have += (occ[i] = podHas(i)) ? 1 : 0;
    int k = have - n;
    for (int i = count - 1; i >= 0 && k > 0; --i) {
        if (!occ[i]) continue;
        auto const& p = data::kPods[i];
        cmd(std::format("kill @e[type=villager_v2,x={},y={},z={},dx=0,dy=1,dz=0]", p.x, data::kPodY, p.z));
        cmd(std::format("setblock {} {} {} glass", p.x, data::kPodY, p.wz));
        --k;
    }
}

void Sites::tFill(int n, std::optional<Vec3> src) {
    if (!near(where(src), "t")) return say("人不在测试村旁边：先输 /ifd go_t");
    if (mFilling) return say("还在放村民，等聊天栏说放完了再输");
    int               count = static_cast<int>(std::size(data::kPods));
    std::vector<bool> occ(count);
    int               have = 0;
    for (int i = 0; i < count; ++i) have += (occ[i] = podHas(i)) ? 1 : 0;
    mNotified = false;
    if (have > n) {
        removeVillagers(n);
        return say(std::format("撤到 {} 个村民了（撤掉的格子酿造台也拆了，床还是 30 张）。剩下的都上过班，不用等，直接 t_start", n));
    }
    if (have == n) return say(std::format("已经是 {} 个村民", n));
    std::vector<int> todo;
    for (int i = 0; i < count && static_cast<int>(todo.size()) < n - have; ++i) {
        if (!occ[i]) todo.push_back(i);
    }
    mFilling        = true;
    int           gen   = ++mFillGen;
    std::uint64_t delay = 0;
    auto          done  = [this, n] {
        mFilling = false;
        say(std::format("放完了：{} 个村民。输 /ifd t_work 拨到上班前 15 秒，等他们上过一次班才开始刷", n));
    };
    if (have == 0) {
        // The first villager gets no workstation yet and only claims the centre bed (the centre is the first claimed POI);
        // the other 29 beds and its brewing stand come 10 seconds later.
        int first = todo.front();
        todo.erase(todo.begin());
        auto const& p = data::kPods[first];
        cmd(std::format("summon villager {} {} {} 0 0 minecraft:spawn_cleric", p.x, data::kPodY, p.z));
        say("放了第一个村民（还没给酿造台），等它认中心床；10 秒后放其余 29 张床，之后每 5 秒放一个村民");
        delay      = 200;
        bool last  = todo.empty();
        after(delay, [this, gen, first, last, done] {
            if (gen != mFillGen) return;
            reportCenterBed();
            for (std::size_t b = 1; b < std::size(data::kBeds); ++b) {
                cmd(std::format("setblock {} {} {} {}", data::kBeds[b].x, data::kBedY, data::kBeds[b].z, data::kBedBlock));
            }
            auto const& p = data::kPods[first];
            cmd(std::format("setblock {} {} {} brewing_stand", p.x, data::kPodY, p.wz));
            if (last) done();
        });
    }
    for (std::size_t k = 0; k < todo.size(); ++k) {
        int  i    = todo[k];
        bool last = k + 1 == todo.size();
        after(delay + 100 * (k + 1), [this, gen, i, last, done] {
            if (gen != mFillGen) return;
            auto const& p = data::kPods[i];
            cmd(std::format("setblock {} {} {} brewing_stand", p.x, data::kPodY, p.wz));
            cmd(std::format("summon villager {} {} {} 0 0 minecraft:spawn_cleric", p.x, data::kPodY, p.z));
            if (last) done();
        });
    }
}

// New in the mod: read from the game whether the centre bed got claimed in those 10 seconds.
void Sites::reportCenterBed() {
    auto cb = mW.centerBed({TX, data::kBedY, TZ});
    if (!cb.claimed) {
        return say("中心床还没认上（第一个村民 10 秒里没认床）：中心不一定在中心床上，放完先看 /vv info 的中心；要重来 t_clear、t_build");
    }
    if (!cb.villageCenter) return say("中心床认上了");
    auto const& c = *cb.villageCenter;
    if (c.x == TX && c.z == TZ) return say(std::format("中心床认上了：读到的村庄中心 ({}, {}, {})，就在中心床床头", c.x, c.y, c.z));
    say(std::format("中心床认上了，但读到的村庄中心在 ({}, {}, {})，不在中心床床头 ({}, {})：截图发我", c.x, c.y, c.z, TX, TZ));
}

void Sites::tWork() {
    int t = mW.timeOfDay();
    for (int w : SHIFTS) {
        int left = ((w - t) % 24000 + 24000) % 24000;
        if (left > 0 && left <= LEAD) return say(std::format("离上班只剩 {} 秒，不拨了", (left + 19) / 20));
    }
    int best = 1 << 30, w0 = 0;
    for (int c : SHIFTS) {
        int d = ((c - LEAD - t) % 24000 + 24000) % 24000;
        if (d == 0) d = 24000;
        if (d < best) {
            best = d;
            w0   = c;
        }
    }
    if (cmd(std::format("time add {}", best))) {
        say(std::format("时间往后拨了 {} 刻，15 秒后{}上班。刷出第一只时聊天栏会说，那时再 t_start（或 t_auto_a）", best, w0 == 0 ? "早上" : "下午"));
    }
}

Segment Sites::newSeg(std::string label) {
    Segment s;
    s.n     = ++mSegN;
    s.label = std::move(label);
    s.t0    = now();
    s.cap   = tVillagers() / 10;
    s.real  = !mInstant;
    s.size  = 2 * mPlat + 1;
    s.wet   = mWet;
    return s;
}

void Sites::loadResults() {
    if (mLoaded) return;
    mLoaded = true;
    if (auto v = mW.load("results"); v && v->is_array()) {
        std::vector<Result> stored;
        for (auto const& j : *v) stored.push_back(resultFromJson(j));
        stored.insert(stored.end(), mResults.begin(), mResults.end());
        mResults = std::move(stored);
    }
}

void Sites::saveResults() {
    nlohmann::json arr = nlohmann::json::array();
    for (auto const& r : mResults) arr.push_back(toJson(r));
    mW.save("results", arr);
}

void Sites::tStop(bool silent) {
    if (!mSeg) {
        if (!silent) say("测试村没在计时");
        return;
    }
    mSeg->t1 = now();
    loadResults();
    auto r = summarize(*mSeg, now(), mW.clock());
    mResults.push_back(r);
    saveResults();
    auto rec   = toJson(r);
    rec["day"] = mW.today();
    rec["n"]   = mSeg->n;
    mW.append("tests", rec);
    mSeg.reset();
    if (!silent) say(tLine(r, TX, TZ));
}

void Sites::tStart(std::optional<Vec3> src) {
    if (!near(where(src), "t")) return say("人不在测试村旁边：先输 /ifd go_t（挂机就站在那）");
    if (mSeg) tStop(false);
    mSeg = newSeg(tLabel());
    say(std::format("测试村开始计时：{}。人别走开，别退出存档", mSeg->label));
    board(true);
}

void Sites::tShow() {
    loadResults();
    std::vector<std::string> rows;
    for (auto const& r : mResults) rows.push_back(tLine(r, TX, TZ));
    if (mSeg) rows.push_back(tLine(summarize(*mSeg, now(), mW.clock()), TX, TZ) + "（还在计时）");
    if (rows.empty()) return say("测试村还没计过时");
    say(std::format("测试村结果一共 {} 段（按 T 打开聊天栏截图发我，不用抄）：", rows.size()));
    for (std::size_t i = 0; i < rows.size(); ++i) say(std::format("{}. {}", i + 1, rows[i]));
    say(centerVerdict(mResults, TX, TZ));
}

// Every golem in the test village goes (no drops); the cap starts empty.
void Sites::clearGolems() {
    for (auto const& e : mW.entities(GOLEM, {TX + 0.5, static_cast<double>(P), TZ + 0.5}, 30)) {
        if (!inT(e.pos)) continue;
        mTags.erase(e.id);
        mW.remove(e.id);
    }
    std::erase_if(mTags, [](auto const& kv) { return kv.second.where == "T"; });
}

void Sites::tInstant(bool on) {
    mInstant = on;
    if (on) {
        clearGolems();
        say("测试村：铁傀儡一刷出来就清掉（测平台大小用，名额不会被占）");
    } else {
        say("测试村：铁傀儡照常处死（水推进洞里）");
    }
}

void Sites::tReset() {
    if (mAuto) {
        mAuto.reset();
        say("测试村重搭或拆了，自动跑停了");
    }
    if (mSeg) tStop(true);
    mPlat     = 9;
    mWet      = true;
    mKill     = "lava";
    mInstant  = false;
    mFilling  = false;
    mNotified = false;
    mSeen     = false;
    mT8.reset();
    ++mFillGen; // villagers still waiting to be placed are dropped
    clearGolems();
}

// Gold map: only the platform's stone bricks turn into gold.
void Sites::markGold(int x, int y, int z) {
    if (mW.block({x, y, z}) == "minecraft:stone_bricks") mW.run(std::format("setblock {} {} {} gold_block", x, y, z));
}

// ---------- auto runs ----------

bool Sites::centerBedThere() const {
    auto b = mW.block({data::kBeds[0].x, data::kBedY, data::kBeds[0].z});
    return b.empty() || b == "minecraft:bed";
}

bool Sites::atStand(std::optional<Vec3> l) const {
    return l && (dist(*l, data::kGo_t.at) <= 6 || dist(*l, data::kGo_t_top.at) <= 6);
}

bool Sites::applyCfg(Cfg const& cfg) {
    clearGolems();
    if (cfg.vill) {
        int have = tVillagers();
        if (have < cfg.vill) {
            say(std::format("现在 {} 个村民，这一段要 {} 个，自动跑停了：先 /ifd t_v30、t_work，刷出一只再输 t_auto_a", have, cfg.vill));
            return false;
        }
        if (have > cfg.vill) removeVillagers(cfg.vill);
    }
    runAll(killFor(cfg.kill));
    mKill = cfg.kill;
    runAll(cfg.wet ? std::span<std::string_view const>(data::kWet) : platFor(cfg.size));
    mWet     = cfg.wet;
    mPlat    = cfg.wet ? 9 : (cfg.size - 1) / 2;
    mInstant = cfg.instant;
    if (cfg.breakCenter) {
        runAll(data::kCenterOff);
        say(std::format("拆了中心床（床头 {}, {}, {} 和床脚两格），等 30 秒再开始计。拆了以后测试村的中心回不去了（#25）", data::kBeds[0].x, data::kBedY, data::kBeds[0].z));
    }
    return true;
}

void Sites::autoStart(char which, std::optional<Vec3> src) {
    if (mAuto) return say("已经在自动跑了；要重来先输 /ifd t_auto_stop");
    if (mBusy) return say("金块图还在放，放完再输");
    if (!atStand(where(src))) return say("人不在看台：先输 /ifd go_t（或 go_t_top），等 3 秒再输这条");
    if (mFilling) return say("还在放村民，等聊天栏说放完了再输");
    std::vector<Cfg> list;
    if (which == 'a') {
        list = {
            {"T4", 30, "lava", true, 19, false},
            {"T6", 30, "fire", true, 19, false},
            {"T4", 20, "lava", true, 19, false},
            {"T4", 10, "lava", true, 19, false},
            {"T6", 10, "fire", true, 19, false},
        };
    } else if (which == 'b') {
        list.push_back({"T5", 0, "lava", true, 19, true});
        for (int s : data::kSizes) list.push_back({"T5", 0, "lava", false, s, true});
    } else {
        list.push_back({"T7", 0, "lava", true, 19, true, true, 30 * 20});
    }
    if (!centerBedThere()) {
        return say(
            which == 'c' ? "中心床已经拆过了。要再测一次先 /ifd t_clear、/ifd t_build 重搭"
                         : "中心床拆过了（T7），测试村的中心已经变了，接着跑数就不准：先 /ifd t_clear、/ifd t_build 重搭再跑"
        );
    }
    int v = tVillagers();
    if (v < (which == 'a' ? 30 : 10)) {
        return say(std::format("现在 {} 个村民：{}，先 /ifd t_v30、t_work", v, which == 'a' ? "T4、T6 要从 30 个开始" : "至少要 10 个"));
    }
    if (mSeg) tStop(false);
    cmd("weather clear");
    cmd("gamerule doweathercycle false");
    mAuto = Auto{which, std::move(list), 0, 1, now(), std::nullopt};
    if (!applyCfg(mAuto->list[0])) {
        mAuto.reset();
        return;
    }
    if (!mSeen) mAuto->phase = 0;
    say(std::format(
        "自动跑开始（{}）：一共 {} 段，每段刷满 {} 只或挂满 20 分钟就换下一段，换的时候聊天栏会说。已经放晴、关了下雨。人站在看台别动（走开会暂停），别退出存档；中途要停输 /ifd t_auto_stop",
        planName(which),
        mAuto->list.size(),
        AUTO_N
    ));
    if (mAuto->phase == 0) say("先等测试村刷出第一只（村民刚放好可能要等十几分钟），刷出来才开始计第 1 段");
    board(true);
}

void Sites::autoBegin() {
    auto& a   = *mAuto;
    auto& cfg = a.list[a.i];
    mSeg      = newSeg(std::format("{}｜{}{}", cfg.id, tLabel(), cfg.breakCenter ? "｜拆了中心床" : ""));
    a.phase   = 2;
    a.t       = now();
    say(std::format("自动跑第 {}/{} 段开始：{}", a.i + 1, a.list.size(), mSeg->label));
    board(true);
}

void Sites::autoFinish() {
    auto a = std::move(*mAuto);
    mAuto.reset();
    if (a.which == 'b') {
        runAll(data::kKillLava);
        runAll(data::kWet);
        mKill = "lava";
        mWet  = true;
        mPlat = 9;
    }
    mInstant = false;
    say(std::format(
        "自动跑完了（{} 段）。{}铁傀儡照常处死。输 /ifd t_show 列出全部结果，按 T 打开聊天栏截图发我；要录金块图输 /ifd go_t_top 再 /ifd t_maps{}",
        a.list.size(),
        a.which == 'b' ? "平台铺回你那座（带水、岩浆）、" : "",
        a.which == 'c' ? "。中心床拆了，测试村的中心已经变了，要接着用先 t_clear、t_build 重搭" : ""
    ));
    board(true);
}

void Sites::autoStop() {
    if (!mAuto) return say("没在自动跑");
    if (mSeg) {
        mSeg->note = (mSeg->note.empty() ? "" : mSeg->note + "；") + "中途停了";
        tStop(false);
    }
    mAuto.reset();
    say("自动跑停了。平台和处死留在现在的样子：铺回你那座输 /ifd t_wet、/ifd t_lava、/ifd t_real");
    board(true);
}

void Sites::autoTick() {
    if (!mAuto) return;
    auto& a = *mAuto;
    auto  t = now();
    if (!atStand(mW.player())) {
        if (!a.away) {
            a.away = t;
            say("人离开看台了：自动跑暂停计时（这时刷出来的不算），回到看台（/ifd go_t 或 go_t_top）自动接着跑");
        }
        return;
    }
    if (a.away) {
        auto d = t - *a.away;
        a.away.reset();
        a.t += d;
        if (mSeg) mSeg->paused += d;
        say("回到看台了，接着跑");
    }
    if (a.phase == 0) {
        if (mSeen) {
            autoBegin();
        } else if (t - a.t > FIRST_WAIT) {
            mAuto.reset();
            say("等了 25 分钟一只没刷，自动跑停了：看看村民是不是都上过班（t_work）、村庄显示的白线在不在中心床上");
        }
        return;
    }
    if (a.phase == 1) {
        if (t - a.t >= a.list[a.i].settle.value_or(SETTLE)) autoBegin();
        return;
    }
    if (!mSeg) return;
    auto& s   = *mSeg;
    auto& cfg = a.list[a.i];
    bool  end = s.spawned >= AUTO_N || t - s.t0 - s.paused >= AUTO_MAX;
    if (cfg.kill == "fire" && !cfg.instant && s.firstT && s.died == 0 && t - *s.firstT > FIRE_GIVEUP) {
        s.note = "营火 3 分钟一只没烧死，这一段作废";
        end    = true;
    }
    if (!end) return;
    tStop(false);
    ++a.i;
    if (a.i >= a.list.size()) return autoFinish();
    if (!applyCfg(a.list[a.i])) {
        mAuto.reset();
        return;
    }
    a.phase = 1;
    a.t     = t;
}

// Gold maps replayed one by one (each segment's gold is covered by the next platform); the last of each label only.
void Sites::tMaps(std::optional<Vec3> src) {
    if (mAuto) return say("自动跑着呢，跑完再放金块图");
    if (mBusy) return say("金块图还在放");
    if (!near(where(src), "t")) return say("人不在测试村旁边：先输 /ifd go_t_top");
    loadResults();
    std::vector<std::string>      order;
    std::map<std::string, Result> last;
    for (auto const& r : mResults) {
        if (r.cells.empty() || !r.size) continue;
        if (!last.contains(r.label)) order.push_back(r.label);
        last[r.label] = r;
    }
    if (order.empty()) return say("还没有金块图：先跑 t_auto_b（或者手动 t_start 计一段）");
    if (mSeg) tStop(false);
    mBusy    = true;
    bool was = mInstant;
    mInstant = true;
    clearGolems();
    say(std::format("金块图一共 {} 张，每张停 8 秒，俯视录下来；放完铺回你那座", order.size()));
    for (std::size_t k = 0; k < order.size(); ++k) {
        Result      r     = last[order[k]];
        std::size_t total = order.size();
        after(40 + k * 160, [this, r, k, total] {
            runAll(r.wet ? std::span<std::string_view const>(data::kWet) : platFor(r.size));
            std::set<std::pair<int, int>> uniq(r.cells.begin(), r.cells.end());
            for (auto const& [dx, dz] : r.cells) markGold(TX + dx, P, TZ + dz);
            say(std::format("金块图 {}/{}：{}｜刷出 {} 只，金块 {} 格（同一格刷两次只算一块）", k + 1, total, r.label, r.spawned, uniq.size()));
        });
    }
    after(40 + order.size() * 160, [this, was] {
        runAll(data::kWet);
        mWet     = true;
        mPlat    = 9;
        mInstant = was;
        mBusy    = false;
        say("金块图放完了，平台铺回你那座（带水）");
    });
}

// ---------- getting around ----------

void Sites::go(std::string const& zone, std::optional<Vec3> src) {
    auto p = where(src);
    if (!p) return;
    if (!near(p, "r1") && !near(p, "r2") && !near(p, "r3") && !near(p, "r4") && !near(p, "t") && !near(p, "t8")) {
        auto state    = mW.load("ifd").value_or(nlohmann::json::object());
        if (!state.is_object()) state = nlohmann::json::object();
        state["back"] = {p->x, p->y, p->z};
        mW.save("ifd", state);
    }
    auto g = goOf(zone);
    if (!g) return say("没有这个地方：" + zone);
    if (!mW.run(std::format("tp @s {} {} {} facing {} {} {}", g->at[0], g->at[1], g->at[2], g->look[0], g->look[1], g->look[2]))) {
        return say("传送失败");
    }
    std::string up = zone;
    for (auto& ch : up) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    std::string msg = zone == "t_top" ? std::string("到测试村正上空了，往下看就是整块平台和金块；挂机也可以站这（往上别超过 y=312，离村庄太远不刷）")
                                      : std::format("到 {} 了。等 3 秒（区块加载）再输 /ifd {}_build", zone == "t" ? "测试村看台" : up, zone);
    say(msg + "；回原处输 /ifd back");
}

void Sites::back(std::optional<Vec3> src) {
    auto p     = where(src);
    auto state = mW.load("ifd");
    if (!p || !state || !state->is_object() || !(*state).contains("back") || !(*state)["back"].is_array() || (*state)["back"].size() != 3) {
        return say("没记下原来的位置（是从场地直接输的 go？）");
    }
    auto const& b = (*state)["back"];
    if (!mW.run(std::format("tp @s {} {} {}", b[0].get<double>(), b[1].get<double>(), b[2].get<double>()))) return say("传送失败");
    say("回原处了");
}

// ---------- events ----------

void Sites::onGolemSpawn(std::int64_t id, Vec3 const& l) {
    if (mTags.contains(id)) return;
    auto t = now();
    if (mC.on && !mC.tEnd && inMain(l)) {
        ++mC.spawned;
        ++mC.ys[static_cast<int>(std::floor(l.y + 0.01))];
        int bx = static_cast<int>(std::floor(l.x)), bz = static_cast<int>(std::floor(l.z));
        if (mC.box) {
            auto& b = *mC.box;
            b       = {std::min(b[0], bx), std::max(b[1], bx), std::min(b[2], bz), std::max(b[3], bz)};
        } else {
            mC.box = std::array<int, 4>{bx, bx, bz, bz};
        }
        if (!mC.first) mC.first = t;
        mTags[id] = {"main", t, std::nullopt};
    } else if (inR1(l)) {
        mTags[id] = {std::string("R1") + data::kR1Pits[nearestPit(l)].key, t, std::nullopt};
    } else if (inR3(l)) {
        mTags[id] = {std::string("R3 ") + (l.x < 3000 ? "3×3" : "4×4"), t, std::nullopt};
    } else if (inT(l)) {
        mSeen        = true;
        bool counted = mSeg && !(mAuto && mAuto->away);
        if (counted) {
            auto& s = *mSeg;
            ++s.spawned;
            if (!s.firstT) s.firstT = t;
            int bx = static_cast<int>(std::floor(l.x)), bz = static_cast<int>(std::floor(l.z));
            int fy = static_cast<int>(std::floor(l.y + 0.01));
            int r  = std::max(std::abs(bx - TX), std::abs(bz - TZ));
            ++s.rings[r];
            switch (spotKind(l.x, l.z)) {
            case 0:
                ++s.frac.mid;
                break;
            case 1:
                ++s.frac.corner;
                break;
            default:
                ++s.frac.other;
                break;
            }
            if (fy == P + 1 && r <= mPlat) {
                if (s.cells.size() < 120) s.cells.emplace_back(bx - TX, bz - TZ);
                markGold(bx, P, bz);
            } else {
                ++s.outside;
            }
        } else if (!mSeg && !mNotified && !mAuto) {
            mNotified = true;
            say("测试村刷出第一只了，可以输 /ifd t_start 开始计时（或者 t_auto_a 自动跑）");
        }
        if (mInstant) {
            mW.remove(id);
        } else {
            mTags[id] = {"T", t, counted ? std::optional<int>(mSeg->n) : std::nullopt};
            if (mT8 && mT8->waiting) t8Capture(id, l);
        }
    }
}

// ---------- T8: how far a golem must go before it stops taking a golem place ----------

void Sites::t8Start(std::optional<Vec3> src) {
    if (!inZone(src, "t8")) return say("人不在这块场地旁边：先输 /ifd go_t8，等 3 秒再输这条");
    if (mAuto) return say("自动跑着呢：要手动做先输 /ifd t_auto_stop");
    if (mInstant) return say("现在是一刷出来就清掉，抓不到铁傀儡：先输 /ifd t_real");
    if (!mW.villageAround({TX, data::kBedY, TZ})) return say("读不到测试村的村庄：先 /ifd t_build、t_v30");
    mT8 = T8{};
    say("T8 开始：等测试村刷出下一只铁傀儡，刷出来就把它挪到跑道上，从村庄盒子东边开始每 40 秒往外挪 8 格，最远 64 格；它一不占名额，聊天栏会说在盒子外几格（状态栏「傀儡」也会少一）。人就站在这里别走开");
}

void Sites::t8Capture(std::int64_t id, Vec3 const& at) {
    auto v = mW.villageAround({TX, data::kBedY, TZ});
    if (!v) return;
    mT8->waiting = false;
    mT8->id      = id;
    mT8->edge    = v->bounds.max.x;
    mT8->at      = at;
    mT8->step    = 0;
    mTags[id]    = {"T8", now(), std::nullopt}; // not part of a test segment's deaths from here on
    say("抓到一只，挪到跑道上");
    t8Move();
}

void Sites::t8Move() {
    auto& s  = *mT8;
    int   d  = T8_STEPS[s.step];
    Vec3  to{std::floor(s.edge) + d + 0.5, static_cast<double>(P + 1), TZ + 0.5};
    bool  ok = mW.run(std::format(
        "tp @e[type=iron_golem,c=1,x={:.2f},y={:.2f},z={:.2f},r=4] {} {} {}",
        s.at.x,
        s.at.y,
        s.at.z,
        to.x,
        to.y,
        to.z
    ));
    if (!ok) {
        mT8.reset();
        return say("没找到那只铁傀儡，T8 停了");
    }
    s.at      = to;
    s.movedAt = now();
    say(std::format("铁傀儡在村庄盒子外 {} 格了（第 {}/{} 段，40 秒后再往外挪）", d, s.step + 1, std::size(T8_STEPS)));
}

void Sites::t8Second() {
    if (!mT8 || mT8->waiting) return;
    auto& s     = *mT8;
    auto  found = mW.entities(GOLEM, s.at, 6);
    auto  it    = std::find_if(found.begin(), found.end(), [&](auto const& e) { return e.id == s.id; });
    if (it == found.end()) {
        mT8.reset();
        return say("跑道上那只铁傀儡没了（死了或者掉下去了），T8 停了");
    }
    s.at   = it->pos;
    auto v = mW.villageAround({TX, data::kBedY, TZ});
    if (!v) {
        mT8.reset();
        return say("读不到测试村的村庄了，T8 停了");
    }
    bool listed = std::find(v->golems.begin(), v->golems.end(), s.id) != v->golems.end();
    if (listed) s.listedOnce = true;
    auto secs = (now() - s.movedAt) / 20;
    int  d    = T8_STEPS[s.step];
    if (!listed && !s.listedOnce) {
        if (now() - s.movedAt < T8_JOIN) return;
        s.waiting = true; // never on the list: wait for the next one
        mTags.erase(s.id);
        return say("这只一直没进名额（不在村庄的铁傀儡名单上），等下一只");
    }
    if (!listed) {
        double dist = boxDistance(v->bounds, s.at);
        say(std::format(
            "离开名额了：铁傀儡在村庄盒子外 {:.1f} 格（挪到 {} 格那一段的第 {} 秒）。跑道上那只留着，要清掉就 /ifd t8_clear",
            dist,
            d,
            secs
        ));
        mW.append("tests", {{"kind", "t8"}, {"left", true}, {"step", d}, {"boxDist", dist}, {"seconds", secs}, {"day", mW.today()}, {"at", mW.clock()}});
        mT8.reset();
        return;
    }
    if (now() - s.movedAt < T8_EVERY) return;
    if (s.step + 1 < static_cast<int>(std::size(T8_STEPS))) {
        ++s.step;
        t8Move();
        return;
    }
    say(std::format("挪到村庄盒子外 {} 格、等了 40 秒，还占着名额", d));
    mW.append("tests", {{"kind", "t8"}, {"left", false}, {"step", d}, {"day", mW.today()}, {"at", mW.clock()}});
    mT8.reset();
}

void Sites::onGolemDie(std::int64_t id, std::string const& cause) {
    auto it = mTags.find(id);
    if (it == mTags.end()) return;
    Tag g = it->second;
    mTags.erase(it);
    auto t    = now();
    auto took = g.t ? ticksToSec(t - *g.t) : 0.0;
    if (g.where == "main") {
        if (mC.on && !mC.tEnd) {
            ++mC.died;
            addCause(mC, cause);
        }
    } else if (g.where.starts_with("R1")) {
        int k = g.where.back() - 'A';
        if (k >= 0 && k < 5) {
            ++mR1Died[k];
            mR1Kt[k].push_back(took);
        }
        mR1LastDeath = t;
    } else if (g.where == "T") {
        if (mSeg && g.seg == mSeg->n) {
            ++mSeg->died;
            mSeg->killT.push_back(took);
        }
    } else if (g.where.starts_with("R3 ")) {
        (g.where.ends_with("3×3") ? mR3Res3 : mR3Res4).push_back(took);
        if (mR3Res3.size() + mR3Res4.size() >= 6) r3Report(false);
    }
}

void Sites::onCatSpawn(Vec3 const& l) {
    if (mC.on && !mC.tEnd && inMain(l)) ++mC.cats;
}

void Sites::onItemSpawn(Vec3 const& l) {
    if (!inR1(l)) return;
    auto& list = mR1Items[nearestPit(l)];
    if (list.size() < 300) list.push_back(l.y);
}

void Sites::second() {
    if (mC.on && mC.origin && !mC.tEnd && now() % 100 < 20) {
        auto s     = readBoxes();
        mC.nowIron  = s.iron;
        mC.nowPoppy = s.poppy;
    }
    autoTick();
    if (mSeg && mSeg->real && !(mAuto && mAuto->away)) {
        int alive = static_cast<int>(std::count_if(mTags.begin(), mTags.end(), [](auto const& kv) { return kv.second.where == "T"; }));
        if (alive >= std::max(1, mSeg->cap)) mSeg->full += 20;
    }
    if ((mC.on && mC.origin && !mC.tEnd) || mSeg || mAuto) board(false);
    if (!mR3Reported && now() - mR3T0 > 90 * 20) r3Report(true);
    t8Second();
}

void Sites::onTick() {
    auto t = now();
    while (!mTimers.empty() && mTimers.begin()->first <= t) {
        auto fn = std::move(mTimers.begin()->second);
        mTimers.erase(mTimers.begin());
        fn();
    }
    if (!mNextSecond) mNextSecond = t + 20;
    if (t >= mNextSecond) {
        mNextSecond = t + 20;
        second();
    }
}

// ---------- commands ----------

void Sites::command(std::string const& m, std::optional<Vec3> src) {
    static std::set<std::string> const autoBlock = [] {
        std::set<std::string> s{"t_v10", "t_v20", "t_v30", "t_work", "t_start", "t_stop", "t_instant", "t_real", "t_maps", "t_forget",
                                "t_wet", "t_lava", "t_fire"};
        for (int size : data::kSizes) s.insert(std::format("t_p{}", size));
        return s;
    }();
    if (mAuto && autoBlock.contains(m)) return say("自动跑着呢：要手动做先输 /ifd t_auto_stop");

    // Site functions: only when the player stands by that site (its chunks are loaded).
    auto guarded = [&](char const* zone, auto&& body) {
        if (!inZone(src, zone)) return say(std::format("人不在这块场地旁边：先输 /ifd go_{}，等 3 秒再输这条", zone));
        body();
    };

    if (m == "help") {
        say("刷铁塔设计包：count_start 开始计数（站在交易所里输）、count_show 看结果、count_stop 停、count_rescan 重扫箱子");
        say("对照：go_r1 / r1_build / r1_drop / r1_check / r1_clear；go_r2 / r2_build / r2_water / r2_clear；go_r3 / r3_build / r3_drop / r3_status / r3_clear；back 回原处");
        say("测试村：go_t（看台）go_t_top（正上空）/ t_build / t_v30 t_v20 t_v10 / t_work / 自动跑 t_auto_a（T4、T6）t_auto_b（T5）t_auto_c（T7 拆中心床，放最后）t_auto_stop / t_show t_maps t_forget");
        say("测试村手动：t_start t_stop / t_real t_instant / t_wet t_p19 t_p17 t_p15 t_p13 t_p11 t_p9 t_p7 t_p5 / t_lava t_fire / t_clear");
        say("天气：sun 放晴并关掉下雨，weather_on 恢复");
    } else if (m == "sun") {
        mW.run("weather clear");
        mW.run("gamerule doweathercycle false");
        say("已放晴，并关掉了天气变化（测速时不下雨）。测完输 /ifd weather_on 恢复");
    } else if (m == "weather_on") {
        mW.run("gamerule doweathercycle true");
        say("天气变化已恢复");
    } else if (m == "count_start") {
        countStart(src);
    } else if (m == "count_show") {
        say(counterSummary(mC, now()));
    } else if (m == "count_stop") {
        if (mC.on && !mC.tEnd) {
            mC.tEnd = now();
            board(true);
        }
        say(counterSummary(mC, now()));
    } else if (m == "count_rescan") {
        if (!mC.origin) return say("还没开始：先输 /ifd count_start");
        auto before = readBoxes();
        scanBoxes();
        auto after = readBoxes();
        // What was already in newly found containers is not output: shift the base by the difference.
        mC.baseIron  += after.iron - before.iron;
        mC.basePoppy += after.poppy - before.poppy;
        mC.nowIron    = after.iron;
        mC.nowPoppy   = after.poppy;
        say(std::format("重扫完了：现在 {} 个箱子、木桶、漏斗", after.n));
    } else if (m.starts_with("go_")) {
        go(m.substr(3), src);
    } else if (m == "back") {
        back(src);
    } else if (m == "r1_build") {
        guarded("r1", [&] {
            r1Reset();
            runQuiet(data::kR1Build);
            say("R1 搭好了：从西往东是下半砖、整块石砖、打开的栅栏门（这三个托岩浆）、营火、岩浆块（这两个不放岩浆）。输 /ifd r1_drop 往五个坑里各丢一只铁傀儡");
        });
    } else if (m == "r1_drop") {
        r1Drop(src);
    } else if (m == "r1_check") {
        r1Check();
    } else if (m == "r1_clear") {
        guarded("r1", [&] {
            runQuiet(data::kR1Clear);
            say("R1 拆掉了");
        });
    } else if (m == "r2_build") {
        guarded("r2", [&] {
            runQuiet(data::kR2Build);
            say("R2 搭好了（还没放水）：西边那块等会儿整圈放水源，东边照你生存那座。输 /ifd r2_water 两边同时放水");
        });
    } else if (m == "r2_water") {
        guarded("r2", [&] {
            runQuiet(data::kR2Water);
            say("水放好了：看西边那块水有没有往里长满、岩浆有没有变黑曜石。重来就再输 r2_build、r2_water");
        });
    } else if (m == "r2_clear") {
        guarded("r2", [&] {
            runQuiet(data::kR2Clear);
            say("R2 拆掉了");
        });
    } else if (m == "r3_build") {
        guarded("r3", [&] {
            runQuiet(data::kR3Build);
            say("R3 搭好了：西边 3×3（你那座），东边 4×4。等水流满（10 秒左右）再输 /ifd r3_drop");
        });
    } else if (m == "r3_drop") {
        r3Drop(src);
    } else if (m == "r3_status") {
        r3Status();
    } else if (m == "r3_clear") {
        guarded("r3", [&] {
            runQuiet(data::kR3Clear);
            say("R3 拆掉了");
        });
    } else if (m == "r4_build") {
        // R4: villager safety checks (12-03). Building again replaces the test villagers (a witch or zombie villager goes too).
        guarded("r4", [&] {
            runQuiet(data::kR4Build);
            say("R4 搭好了：西边两个玻璃格测僵尸（东边那格朝南开着一面当对照），中间那格测闪电（高度照你那座），东边测铁傀儡；每个格子里一个测试村民。要换新村民就再输一次 /ifd r4_build");
        });
    } else if (m == "r4_clear") {
        guarded("r4", [&] {
            runQuiet(data::kR4Clear);
            say("R4 拆掉了");
        });
    } else if (m == "t8_build") {
        guarded("t8", [&] {
            runQuiet(data::kT8Build);
            say("T8 跑道搭好了：从测试村东墙往外接一条玻璃跑道。人就站在这里，等测试村的村民上过班，再输 /ifd t8_start");
        });
    } else if (m == "t8_clear") {
        guarded("t8", [&] {
            mT8.reset();
            runQuiet(data::kT8Clear);
            say("T8 跑道拆掉了");
        });
    } else if (m == "t8_start") {
        t8Start(src);
    } else if (m == "t8_stop") {
        if (!mT8) return say("T8 没在跑");
        mT8.reset();
        say("T8 停了");
    } else if (m == "t_build") {
        guarded("t", [&] {
            runQuiet(data::kTBuild);
            tReset();
            say("测试村搭好了（平台、水、岩浆、30 个村民格、中心床）。输 /ifd t_v30 放村民：先放 1 个认中心床，10 秒后放其余 29 张床，之后每 5 秒一个");
        });
    } else if (m == "t_clear") {
        guarded("t", [&] {
            tReset();
            runQuiet(data::kTClear);
            say("测试村拆掉了");
        });
    } else if (m == "t_wet") {
        guarded("t", [&] {
            runQuiet(data::kWet);
            mPlat = 9;
            mWet  = true;
            say("平台铺回 19×19、水放回去了（你那座的样子）。真实处死测村民数用这个");
        });
    } else if (m.starts_with("t_p")) {
        int size = std::atoi(m.c_str() + 3);
        guarded("t", [&] {
            int i = sizeIndex(size);
            runQuiet(data::kPlat[i]);
            mPlat           = data::kRadius[i];
            mWet            = false;
            std::string what = data::kRadius[i] == 9 ? std::string("平台铺满 19×19，水清掉了（你那座去掉水）")
                                                     : std::format("平台只留中间 {}×{}（水清掉了）", size, size);
            say(what + "。手动测平台大小前先输 /ifd t_instant（一刷出来就清掉）");
        });
    } else if (m == "t_fire") {
        guarded("t", [&] {
            runQuiet(data::kKillFire);
            mKill = "fire";
            say("洞底换成营火了（岩浆拿掉了）：铁傀儡掉下去慢慢烧。换回岩浆输 /ifd t_lava");
        });
    } else if (m == "t_lava") {
        guarded("t", [&] {
            runQuiet(data::kKillLava);
            mKill = "lava";
            say("洞底换回岩浆了（你那座的样子）");
        });
    } else if (m == "t_v10" || m == "t_v20" || m == "t_v30") {
        tFill(std::atoi(m.c_str() + 3), src);
    } else if (m == "t_work") {
        tWork();
    } else if (m == "t_start") {
        tStart(src);
    } else if (m == "t_stop") {
        tStop(false);
        board(true);
    } else if (m == "t_show") {
        tShow();
    } else if (m == "t_instant") {
        tInstant(true);
    } else if (m == "t_real") {
        tInstant(false);
    } else if (m == "t_auto_a" || m == "t_auto_b" || m == "t_auto_c") {
        autoStart(m.back(), src);
    } else if (m == "t_auto_stop") {
        autoStop();
    } else if (m == "t_maps") {
        tMaps(src);
    } else if (m == "t_forget") {
        mResults.clear();
        mLoaded = true;
        saveResults();
        say("测试村存的结果清空了");
    } else {
        say("不认识的指令：" + m);
    }
}

} // namespace vv::ifd
