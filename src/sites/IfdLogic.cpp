#include "sites/IfdLogic.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <memory>
#include <set>
#include <tuple>

#include "core/VillageChanges.h"
#include "core/VillageFormula.h"
#include "core/VillageStatus.h"
#include "sites/IfdData.h"

namespace vv::ifd {

namespace {

constexpr int P  = data::kP;
constexpr int TX = data::kTX, TZ = data::kTZ;

constexpr int ZONE_H = 48, ZONE_V = 24; // main tower: golems within this of the counter's origin
constexpr int SCAN_H = 16, SCAN_V = 10; // main tower: containers within this

constexpr char const* GOLEM    = "minecraft:iron_golem";
constexpr char const* VILLAGER = "minecraft:villager_v2";

// An auto run segment ends at this many golems or this long (ticks, the player's time at the stand). t_long (12-05)
// switches to the long pair for sped-up runs: 25 golems is about ±20% (Poisson), 100 about ±10%.
constexpr int           AUTO_N = 25, AUTO_N_LONG = 100;
constexpr std::uint64_t AUTO_MAX = 20 * 60 * 20, AUTO_MAX_LONG = 80 * 60 * 20;
constexpr std::uint64_t SETTLE = 10 * 20, FIRST_WAIT = 25 * 60 * 20, FIRE_GIVEUP = 180 * 20;
constexpr int           SHIFTS[] = {0, 10000};
constexpr int           LEAD     = 300; // ticks before a work shift starts

// 12-05 second trial: B and G hold the lava on signs (lava one layer up), no longer straight on stone bricks.
char const* const PIT_LABEL[] = {"下半砖", "告示牌托岩浆", "打开的栅栏门", "营火（不放岩浆）", "岩浆块（不放岩浆）", "灵魂营火（不放岩浆）",
                                  "告示牌托岩浆（滑动矿车）", "岩浆块（不放岩浆，滑动矿车）"};
char const* const PIT_SHORT[] = {"下半砖", "告示牌", "栅栏门", "营火", "岩浆块", "灵魂营火", "告示牌滑动矿车", "岩浆块滑动矿车"};
static_assert(std::size(data::kR1Pits) == Sites::kPits && std::size(PIT_LABEL) == Sites::kPits && std::size(PIT_SHORT) == Sites::kPits);

// 12-05 evening: R1's two slide pits (G, H), as said in chat; a cart standing still this long counts as stopped.
std::string const       SLIDE_NAME[] = {"告示牌滑动矿车坑", "岩浆块滑动矿车坑"};
constexpr std::uint64_t R1_STOPPED   = 5 * 20;

bool in(double v, double lo, double hi) { return v >= lo && v < hi; }

bool inR1(Vec3 const& l) { return in(l.x, 2982, 3078) && in(l.z, -6, 6) && in(l.y, 270, 300); } // 12-05: eight pits to x=3072
bool inR3(Vec3 const& l) { return in(l.x, 2970, 3030) && in(l.z, 145, 175) && in(l.y, 270, 300); }
bool inT(Vec3 const& l) { return in(l.x, TX - 18, TX + 19) && in(l.z, TZ - 15, TZ + 16) && in(l.y, 276, 298); }

// Near a site (main.js NEAR): the player has to be here for the site's chunks to be loaded.
bool near(std::optional<Vec3> const& l, std::string_view zone) {
    if (zone == "t8" || zone == "t10") return l && in(l->x, 2930, 3181) && in(l->y, 250, 340) && in(l->z, -200, -120); // 12-06: go_t8_out
    if (zone == "t14") return l && in(l->x, 2960, 3061) && in(l->y, 250, 341) && in(l->z, -1010, -899);              // 12-09
    if (!l || !in(l->x, 2960, 3040) || !in(l->y, 250, 340)) return false;
    if (zone == "r1") return in(l->z, -40, 40);
    if (zone == "r2") return in(l->z, 40, 120);
    if (zone == "r3") return in(l->z, 120, 200);
    if (zone == "r4") return in(l->z, 200, 280);
    if (zone == "r7") return in(l->z, 280, 360);
    if (zone == "h") return in(l->z, -640, -480); // small village (12-05)
    return in(l->z, -200, -120);
}

data::Zone const* zoneOf(std::string_view z) {
    if (z == "r1") return &data::kZone_r1;
    if (z == "r2") return &data::kZone_r2;
    if (z == "r3") return &data::kZone_r3;
    if (z == "r4") return &data::kZone_r4;
    if (z == "t") return &data::kZone_t;
    if (z == "t8") return &data::kZone_t8;
    if (z == "r7") return &data::kZone_r7;
    if (z == "t10") return &data::kZone_t10;
    if (z == "h") return &data::kZone_h;
    if (z == "t14") return &data::kZone_t14;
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
    if (z == "r7") return &data::kGo_r7;
    if (z == "t10") return &data::kGo_t10;
    if (z == "h") return &data::kGo_h;
    if (z == "h_top") return &data::kGo_h_top;
    if (z == "t14") return &data::kGo_t14;
    if (z == "t14_top") return &data::kGo_t14_top;
    return nullptr;
}

// T8 (12-06 evening): each hold watches the village this long (game time). Chinese Wiki「铁傀儡迷失」: a lost golem keeps
// its place for a while; one column says 20 minutes (low trust). The runway steps of 12-05 never left simulation distance 12.
constexpr std::uint64_t T8_HOLD = 25 * 60 * 20;
constexpr std::uint64_t T8_JOIN = 10 * 20; // a golem not on the list this long after it was taken never joined it
constexpr std::uint64_t T8_SETTLE = 30 * 20; // 12-07: on the list in the pen by the village this long before it is sent
constexpr double        T8_AWAY = 8;       // the player more than this from the hold's stand: noted in the record

// R7 (12-04): watch the four piston heads this long; warn when a golem lives this long.
constexpr std::uint64_t R7_WATCH = 3 * 20;
constexpr std::uint64_t R7_SLOW  = 120 * 20;
constexpr char const*   ARM      = "minecraft:piston_arm_collision";
constexpr char const*   TRIDENT  = "minecraft:thrown_trident";

int sizeIndex(int size) {
    for (int i = 0; i < static_cast<int>(std::size(data::kSizes)); ++i) {
        if (data::kSizes[i] == size) return i;
    }
    return 0;
}

std::span<std::string_view const> platFor(int size) { return data::kPlat[sizeIndex(size)]; }
std::span<std::string_view const> killFor(std::string const& kill) {
    if (kill == "fire") return data::kKillFire;
    if (kill == "soul") return data::kKillSoul;
    return data::kKillLava;
}

bool slowKill(std::string const& kill) { return kill == "fire" || kill == "soul"; }

// One word for the way the golems die, as in the chat lines.
char const* killWord(std::string const& kill) { return kill == "fire" ? "营火" : kill == "soul" ? "灵魂营火" : "岩浆"; }

int nearestPit(Vec3 const& l) {
    int best = 0;
    for (int i = 1; i < Sites::kPits; ++i) {
        if (std::abs(data::kR1Pits[i].x + 0.5 - l.x) < std::abs(data::kR1Pits[best].x + 0.5 - l.x)) best = i;
    }
    return best;
}

std::string platName(int size, bool wet) {
    return wet ? std::format("{}×{} 带水{}", size, size, size == 19 ? "（你那座）" : "") : std::format("{}×{} 不带水", size, size);
}

std::string platShort(int size, bool wet) { return std::format("{}×{} {}", size, size, wet ? "带水" : "不带水"); }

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
    if (which == 'a') return "T4、T6，村民 30→20→10，岩浆、营火、灵魂营火";
    if (which == 'b') return "T5，平台九档";
    return "T7，拆中心床";
}

// T10: villages around the test village and the outposts.
bool inT10Area(RealBox const& b) { return b.max.x >= 2900 && b.min.x <= 3250 && b.max.z >= -260 && b.min.z <= -60; }

bool holds(RealBox const& b, BlockPos const& p) {
    return p.x >= b.min.x && p.x <= b.max.x && p.y >= b.min.y && p.y <= b.max.y && p.z >= b.min.z && p.z <= b.max.z;
}

long long rnd(double v) { return std::llround(v); }

std::string boxText(RealBox const& b) {
    return std::format("x {}～{}、y {}～{}、z {}～{}", rnd(b.min.x), rnd(b.max.x), rnd(b.min.y), rnd(b.max.y), rnd(b.min.z), rnd(b.max.z));
}

std::string posText(BlockPos const& p) { return std::format("({}, {}, {})", p.x, p.y, p.z); }

// A bed POI may sit on the head or the foot (foot one block north for direction 0).
bool bedAt(BlockPos const& poi, BlockPos const& head) { return poi.x == head.x && poi.y == head.y && (poi.z == head.z || poi.z == head.z - 1); }

nlohmann::json boxJson(RealBox const& b) {
    return nlohmann::json::array({nlohmann::json::array({b.min.x, b.min.y, b.min.z}), nlohmann::json::array({b.max.x, b.max.y, b.max.z})});
}

nlohmann::json posJson(BlockPos const& p) { return nlohmann::json::array({p.x, p.y, p.z}); }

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
            "t8_far",    "t8_out",    "t8_late", "t8_drop",     "t8_stop",     "t8_clear",  "go_r7",      "r7_build",
            "r7_fire",   "r7_wet",
            "r7_dry",    "r7_drop",   "r7_check",   "r7_kick",     "r7_clear",   "t_blocks",   "r5_rod",
            "t_soul",    "t_long",    "go_t10",     "t10_read",    "t10_clear",  "mobs",
            // small village (12-05)
            "go_h",      "go_h_top",  "h_build",    "h_v10",       "h_work",     "h_read",     "h_auto_a",
            "h_auto_b",  "h_auto_stop", "h_show",   "h_maps",      "h_forget",   "h_clear",
            // T14 villagers spread over the village (12-09)
            "go_t14",    "go_t14_top", "t14_build", "t14_v10",     "t14_work",   "t14_read",   "t14_auto",
            "t14_auto_stop", "t14_show", "t14_forget", "t14_clear",
        };
        for (int dist : data::kT10Dists) v.push_back(std::format("t10_{}", dist));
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
        say(std::format("{} 条指令全失败了，人是不是不在测试村旁边", bad));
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
    say(std::format("开始计数，原点 ({}, {}, {})", mC.origin->x, mC.origin->y, mC.origin->z));
    scanBoxes();
    auto s       = readBoxes();
    mC.baseIron  = mC.nowIron = s.iron;
    mC.basePoppy = mC.nowPoppy = s.poppy;
    say(std::format("扫到 {} 个箱子、木桶、漏斗，现在有铁锭 {}、虞美人 {}", s.n, s.iron, s.poppy));
    board(true);
}

void Sites::board(bool force) {
    if (!mC.origin && !mSeg && !mAuto && !mHSeg && !mHAuto && !force) return;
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
    if (mHSeg) { // small village (12-05)
        double s = segSec(*mHSeg, now());
        rows.emplace_back("小村·分", static_cast<int>(std::floor(s / 60)));
        rows.emplace_back("小村·刷出", mHSeg->spawned);
        if (s >= 300) rows.emplace_back("小村·每小时", static_cast<int>(jsRound(mHSeg->spawned * 3600 / s)));
    }
    if (mAuto) {
        rows.emplace_back("自动·第几段", static_cast<int>(mAuto->i) + 1);
        rows.emplace_back("自动·共几段", static_cast<int>(mAuto->list.size()));
    } else if (mHAuto) {
        rows.emplace_back("自动·第几段", static_cast<int>(mHAuto->i) + 1);
        rows.emplace_back("自动·共几段", static_cast<int>(mHAuto->list.size()));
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

// ---------- R1: one golem into each of the eight pits ----------

void Sites::r1Reset() {
    for (int i = 0; i < kPits; ++i) {
        mR1Died[i] = mR1Dropped[i] = mR1Extra[i] = mR1Again[i] = mR1DropIron[i] = mR1DropPoppy[i] = 0;
        mR1Kt[i].clear();
        mR1Items[i].clear();
    }
    mR1Dead.clear();
}

int Sites::trackSummoned(Vec3 const& at, std::string const& whereTag, double minY, bool dropped) {
    int n = 0;
    for (auto const& e : mW.entities(GOLEM, at, 2.0)) {
        if (e.pos.y < minY || mTags.contains(e.id) || mR1Dead.contains(e.id)) continue;
        mTags[e.id] = {whereTag, now(), std::nullopt, dropped};
        ++n;
    }
    return n;
}

// 12-05 second trial: the slow pits (magma 50 s) still had the last round's golem when the next r1_drop came. A pit whose
// golem is still in it gets none this round (said), so each pit's golems die one at a time and are timed alone.
bool Sites::r1Alive(int pit) {
    auto const& p    = data::kR1Pits[pit];
    auto        here = mW.entities(GOLEM, {p.x + 0.5, static_cast<double>(P), data::kR1Z + 0.5}, 4.0);
    auto        tag  = std::string("R1") + p.key;
    bool        any  = false;
    for (auto it = mTags.begin(); it != mTags.end();) {
        if (it->second.where != tag) {
            ++it;
            continue;
        }
        bool there = std::any_of(here.begin(), here.end(), [&](auto const& e) { return e.id == it->first; });
        if (!there) { // gone without a death being reported: not waited for
            it = mTags.erase(it);
            continue;
        }
        any = true;
        ++it;
    }
    return any;
}

void Sites::r1Drop(std::optional<Vec3> src) {
    if (!near(where(src), "r1")) return say("人不在 R1 旁边，先输 go_r1");
    std::vector<std::string> waiting;
    int                      dropped = 0;
    for (int i = 0; i < kPits; ++i) {
        auto const& pit = data::kR1Pits[i];
        if (r1Alive(i)) {
            waiting.push_back(PIT_SHORT[i]);
            continue;
        }
        Vec3 at{pit.x + 0.5, static_cast<double>(P + 1), data::kR1Z + 0.5};
        if (!mW.run(std::format("summon iron_golem {} {} {}", at.x, at.y, at.z))) {
            say(std::format("{}：召唤失败", PIT_LABEL[i]));
            continue;
        }
        // Only the one just summoned (feet at the summon height), never a golem already lying dead in the pit.
        if (trackSummoned(at, std::string("R1") + pit.key, P + 0.5, true) > 0) ++mR1Dropped[i];
        ++dropped;
    }
    if (waiting.empty()) return say("八个坑各丢了一只，都死了再丢，丢够 5 轮输 r1_check");
    say(std::format("丢了 {} 只，{}上一只还没死，这次没丢", dropped, join(waiting, "、")));
    say("都死了再丢，每个坑丢够 5 只输 r1_check");
}

void Sites::r1Check() {
    say("R1 结果");
    nlohmann::json rec{{"kind", "r1"}, {"pits", nlohmann::json::array()}, {"day", mW.today()}, {"at", mW.clock()}};
    for (int i = 0; i < kPits; ++i) {
        auto const&           pit = data::kR1Pits[i];
        std::vector<BlockPos> locs{
            {pit.x, pit.chestY, data::kR1Z}
        };
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dz = -1; dz <= 1; ++dz) locs.push_back({pit.x + dx, pit.chestY + 1, data::kR1Z + dz});
        }
        bool cartPit  = data::kR1CartPits.find(pit.key) != std::string_view::npos;
        bool slidePit = data::kR1SlidePits.find(pit.key) != std::string_view::npos;
        // 12-05 third trial: the slide pits have no chest or hoppers. Reading their stone floor came back with the sliding
        // cart's inventory four times over (65 iron for 13 dropped), so nothing there is read as a block.
        std::vector<ContainerRow> rows;
        if (!slidePit) {
            for (auto const& l : locs) {
                if (auto r = mW.container(l)) rows.push_back({l, *r});
            }
        }
        auto s        = sumContainers(rows);
        int  boxIron  = s.iron;
        nlohmann::json pj{{"pit", std::string(1, pit.key)}, {"label", PIT_LABEL[i]}};
        // 12-05: the cart pits have rails and minecarts with hopper under the layer that holds the golem; what is still in
        // the carts counts too. 12-05 second trial: every cart is listed with where it stands (one pit read 75 iron from
        // four golems: is it one cart, or several, or one from somewhere else).
        std::string cartInfo;
        if (cartPit || slidePit) {
            auto carts   = mW.carts({pit.x + 0.5, static_cast<double>(data::kR1RailY), data::kR1Z + 0.5}, slidePit ? 2.5 : 2.0);
            int  inCarts = 0, cartPoppy = 0, unknown = 0;
            std::vector<std::string> each;
            auto list = nlohmann::json::array();
            for (auto const& c : carts) {
                if (c.box.size < 0) ++unknown;
                inCarts   += c.box.iron;
                cartPoppy += c.box.poppy;
                each.push_back(std::format("({:.1f}, {:.1f}) 铁锭 {}", c.pos.x, c.pos.z, c.box.iron));
                list.push_back({{"x", c.pos.x}, {"y", c.pos.y}, {"z", c.pos.z}, {"iron", c.box.iron}, {"poppy", c.box.poppy}, {"size", c.box.size}});
            }
            s.iron  += inCarts;
            s.poppy += cartPoppy;
            pj["carts"] = list;
            if (cartPit) {
                cartInfo = std::format("，矿车 {} 辆、车里还有铁锭 {}{}", carts.size(), inCarts, unknown ? std::format("、{} 辆读不到", unknown) : "");
            } else {
                auto const& sw = mR1Slide[i];
                if (carts.empty()) {
                    cartInfo = "，没找到滑动矿车";
                } else if (carts.size() > 1) {
                    cartInfo = std::format("，滑动矿车有 {} 辆：{}", carts.size(), join(each, "、"));
                } else if (carts[0].box.size < 0) {
                    cartInfo = "，滑动矿车读不到车里";
                } else {
                    auto at = std::format("，车在 ({:.1f}, {:.1f})", carts[0].pos.x, carts[0].pos.z);
                    if (!sw.pos) {
                        cartInfo = "，滑动矿车 1 辆" + at;
                    } else if (now() - sw.movedAt >= R1_STOPPED) {
                        cartInfo = std::format("，滑动矿车停着，{} 秒没动{}", (now() - sw.movedAt) / 20, at);
                    } else {
                        cartInfo = "，滑动矿车在跑" + at;
                    }
                }
            }
        }
        int  n   = mR1Died[i];
        auto per = n ? std::format("，每只平均 {} 个", round1(static_cast<double>(s.iron) / n)) : std::string();
        auto const& kt = mR1Kt[i];
        auto kts = kt.empty() ? std::string()
                              : std::format("，平均 {} 秒死，最慢 {} 秒", avg(kt), *std::max_element(kt.begin(), kt.end()));
        std::string who;
        if (mR1Extra[i]) who += std::format("，其中 {} 只不是 r1_drop 丢的", mR1Extra[i]);
        // 12-05 third trial: almost every golem's death came twice; it is counted once and kept in the record ("again").
        int alive = 0;
        for (auto const& [id, tag] : mTags) alive += tag.where == std::string("R1") + pit.key ? 1 : 0;
        if (alive) who += std::format("，还有 {} 只没死", alive);
        // What the golems dropped (item entities that appeared here) against what was collected: more collected than
        // dropped means items were counted twice or came from somewhere else; less means some were lost.
        auto const& ys = mR1Items[i];
        std::string yInfo;
        if (!ys.empty()) {
            auto inLava = std::count_if(ys.begin(), ys.end(), [](double y) { return y >= P - 1; });
            yInfo       = std::format(
                "；掉落物高度 {:.2f}～{:.2f}，{} 个里 {} 个在 y={} 及以上",
                *std::min_element(ys.begin(), ys.end()),
                *std::max_element(ys.begin(), ys.end()),
                ys.size(),
                inLava,
                P - 1
            );
        }
        std::string dropInfo = std::format("；掉出来铁锭 {}、虞美人 {}", mR1DropIron[i], mR1DropPoppy[i]);
        int lyingIron = 0;
        for (auto const& d : mW.drops({pit.x + 0.5, static_cast<double>(P - 1), data::kR1Z + 0.5}, 2.5)) {
            if (d.type == "minecraft:iron_ingot" && std::abs(d.pos.x - (pit.x + 0.5)) < 1.6 && std::abs(d.pos.z - (data::kR1Z + 0.5)) < 1.6) lyingIron += d.count;
        }
        if (lyingIron) dropInfo += std::format("，坑里还躺着铁锭 {}", lyingIron);
        say(std::format(
            "{}：丢了 {} 只，死了 {} 只{}{}，铁锭 {}、虞美人 {}{}{}{}{}",
            PIT_LABEL[i],
            mR1Dropped[i],
            n,
            kts,
            who,
            s.iron,
            s.poppy,
            cartInfo,
            per,
            yInfo,
            dropInfo
        ));
        pj.update({{"dropped", mR1Dropped[i]}, {"died", n}, {"extra", mR1Extra[i]}, {"again", mR1Again[i]}, {"alive", alive},
                   {"iron", s.iron}, {"poppy", s.poppy}, {"boxIron", boxIron}, {"dropIron", mR1DropIron[i]},
                   {"dropPoppy", mR1DropPoppy[i]}, {"lyingIron", lyingIron}, {"items", ys.size()}, {"seconds", kt}});
        rec["pits"].push_back(pj);
    }
    mW.append("tests", rec);
}

// ---------- R1 slide pits (12-05 evening): one minecart with hopper running an S through the 3x3 ----------

namespace {
// The block each rail of the route should be, for testforblock.
std::string slideBlock(int i) {
    return data::kR1SlidePowered[i] ? std::format("golden_rail [\"rail_direction\"={},\"rail_data_bit\"=true]", data::kR1SlideDir[i])
                                    : std::format("rail [\"rail_direction\"={}]", data::kR1SlideDir[i]);
}
} // namespace

// Half a second after building: read every rail of both routes back (the game may reshape rails next to each other) and
// count the carts. Only what is wrong is said.
void Sites::r1SlideBuilt() {
    for (int i = 0; i < kPits; ++i) {
        auto const& pit = data::kR1Pits[i];
        if (data::kR1SlidePits.find(pit.key) == std::string_view::npos) continue;
        auto const&              name = SLIDE_NAME[pit.key - 'G'];
        std::vector<std::string> bad;
        bool                     unpowered = false;
        for (int r = 0; r < static_cast<int>(std::size(data::kR1SlideRoute)); ++r) {
            auto const& c = data::kR1SlideRoute[r];
            int         x = pit.x + c.x, z = data::kR1Z + c.z;
            if (mW.run(std::format("testforblock {} {} {} {}", x, data::kR1RailY, z, slideBlock(r)))) continue;
            if (data::kR1SlidePowered[r]
                && mW.run(std::format("testforblock {} {} {} golden_rail [\"rail_direction\"={},\"rail_data_bit\"=false]", x, data::kR1RailY, z, data::kR1SlideDir[r]))) {
                unpowered = true;
                continue;
            }
            bad.push_back(std::format("({}, {})", x, z));
        }
        if (!bad.empty()) say(std::format("{}的铁轨有 {} 格方向不对：{}", name, bad.size(), join(bad, "、")));
        if (unpowered) say(std::format("{}两头的动力铁轨没通电", name));
        auto n = mW.carts({pit.x + 0.5, static_cast<double>(data::kR1RailY), data::kR1Z + 0.5}, 2.5).size();
        if (n != 1) say(std::format("{}的矿车有 {} 辆，应该是 1 辆", name, n));
    }
}

// Once a second while R1 is built and the player is by it: a cart that has not moved for R1_STOPPED is said once.
void Sites::r1SlideSecond() {
    if (!mR1Built || !near(mW.player(), "r1")) return;
    for (int i = 0; i < kPits; ++i) {
        auto const& pit = data::kR1Pits[i];
        if (data::kR1SlidePits.find(pit.key) == std::string_view::npos) continue;
        auto  found = mW.entities("minecraft:hopper_minecart", {pit.x + 0.5, static_cast<double>(data::kR1RailY), data::kR1Z + 0.5}, 2.5);
        auto& sw    = mR1Slide[i];
        if (found.size() != 1) continue; // none or more: r1_check says it
        auto p = found[0].pos;
        if (!sw.pos || std::hypot(p.x - sw.pos->x, p.z - sw.pos->z) > 0.05) {
            if (sw.pos && sw.told) say(std::format("{}的矿车又跑起来了", SLIDE_NAME[pit.key - 'G']));
            sw.movedAt = now();
            sw.told    = false;
        } else if (!sw.told && now() - sw.movedAt >= R1_STOPPED) {
            sw.told = true;
            say(std::format("{}的矿车停了，在 ({:.1f}, {:.1f})", SLIDE_NAME[pit.key - 'G'], p.x, p.z));
            mW.append("tests", {{"kind", "r1_slide_stopped"}, {"pit", std::string(1, pit.key)}, {"x", p.x}, {"z", p.z}, {"day", mW.today()}, {"at", mW.clock()}});
        }
        sw.pos = p;
    }
}

// ---------- R3: three golems into each hole, timed ----------

void Sites::r3Drop(std::optional<Vec3> src) {
    if (!near(where(src), "r3")) return say("人不在 R3 旁边，先输 go_r3");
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
    say(std::format("第 {} 轮，两边各丢了 3 只，烧完或 90 秒后报结果", mR3Round));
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
            head = std::format("{}：{} 秒，平均 {}，最慢 {}", side, join(nums, "、"), avg(t), t.back());
        }
        return head + (stuck > 0 ? std::format("，{} 只没掉下去", stuck) : std::string());
    };
    say(std::format("R3 第 {} 轮{}｜{}｜{}", mR3Round, timeout ? "，到 90 秒了" : "", part("3×3", mR3Res3), part("4×4", mR3Res4)));
}

void Sites::r3Status() {
    if (!mR3Round) return say("R3 还没丢过，先 r3_build");
    auto left = [&](std::string const& side) {
        return std::count_if(mTags.begin(), mTags.end(), [&](auto const& kv) { return kv.second.where == "R3 " + side; });
    };
    say(std::format(
        "R3 第 {} 轮，过了 {}｜3×3 烧死 {}、场上 {}｜4×4 烧死 {}、场上 {}",
        mR3Round,
        fmtDur(static_cast<double>(now() - mR3T0) / 20),
        mR3Res3.size(),
        left("3×3"),
        mR3Res4.size(),
        left("4×4")
    ));
}

// ---------- villages the sites lay out: test village, small village (12-05) ----------

struct Sites::Layout {
    std::span<data::Pod const>  pods;
    std::span<data::Cell const> beds; // heads; the first is the centre bed
    int                         bedY = 0, podY = 0;
    int                         cx = 0, cz = 0; // centre bed head
    char const*                 zone  = "";     // near(): "t", "h"
    char const*                 place = "";     // "测试村", "小村"
    char const*                 work  = "";     // what to type next once they are all in: "t_work"
    char const*                 next  = "";     // what to type after taking villagers away: "t_start"
    char const*                 fill  = "";     // the fill command without the number: "t_v" (12-05)
};

Sites::Layout const& Sites::testLayout() {
    static Layout const v{data::kPods, data::kBeds, data::kBedY, data::kPodY, TX, TZ, "t", "测试村", "t_work", "t_start", "t_v"};
    return v;
}

Sites::Layout const& Sites::smallLayout() {
    static Layout const v{data::kHPods, data::kHBeds, data::kHBedY, data::kHPodY, data::kHX, data::kHZ, "h", "小村", "h_work", "h_auto_a", "h_v"};
    return v;
}

bool Sites::podHas(Layout const& v, int i) const {
    auto const& p = v.pods[i];
    return !mW.entities(VILLAGER, {p.x + 0.5, static_cast<double>(v.podY), p.z + 0.5}, 1.2).empty();
}

int Sites::villagersIn(Layout const& v) const {
    int n = 0;
    for (int i = 0; i < static_cast<int>(v.pods.size()); ++i) n += podHas(v, i) ? 1 : 0;
    return n;
}

// From the pods far from the centre; the brewing stand goes back to glass, the beds stay.
void Sites::removeVillagersIn(Layout const& v, int n) {
    int               count = static_cast<int>(v.pods.size());
    std::vector<bool> occ(count);
    int               have = 0;
    for (int i = 0; i < count; ++i) have += (occ[i] = podHas(v, i)) ? 1 : 0;
    int k = have - n;
    for (int i = count - 1; i >= 0 && k > 0; --i) {
        if (!occ[i]) continue;
        auto const& p = v.pods[i];
        cmd(std::format("kill @e[type=villager_v2,x={},y={},z={},dx=0,dy=1,dz=0]", p.x, v.podY, p.z));
        cmd(std::format("setblock {} {} {} glass", p.x, v.podY, p.wz));
        --k;
    }
}

void Sites::fillVillagers(Layout const& v, Fill& f, int n, std::optional<Vec3> src, std::function<void()> then) {
    if (!near(where(src), v.zone)) return say(std::format("人不在{}旁边，先输 go_{}", v.place, v.zone));
    if (f.filling) return say("还在放村民，放完再输");
    int               count = static_cast<int>(v.pods.size());
    std::vector<bool> occ(count);
    int               have = 0;
    for (int i = 0; i < count; ++i) have += (occ[i] = podHas(v, i)) ? 1 : 0;
    if (have > n) {
        removeVillagersIn(v, n);
        return say(std::format("撤到 {} 个村民了，直接 {}", n, v.next));
    }
    if (have == n) return say(std::format("现在就是 {} 个村民", n));
    if (have > 0) {
        placeBeds(v); // beds missing after an earlier fill was cut short
        say(std::format("现在 {} 个，补到 {} 个，5 秒放一个", have, n));
    }
    f.todo.clear();
    for (int i = 0; i < count && static_cast<int>(f.todo.size()) < n - have; ++i) {
        if (!occ[i]) f.todo.push_back(i);
    }
    f.filling = true;
    f.target  = n;
    f.failed  = 0;
    f.away    = false;
    f.bedsDue = false;
    f.first   = -1;
    f.then    = std::move(then);
    int gen   = ++f.gen;
    if (have == 0) {
        // The first villager gets no workstation yet and only claims the centre bed (the centre is the first claimed POI);
        // the other beds and its brewing stand come 10 seconds later.
        f.first = f.todo.front();
        f.todo.erase(f.todo.begin());
        auto const& p = v.pods[f.first];
        if (!cmd(std::format("summon villager {} {} {} 0 0 minecraft:spawn_cleric", p.x, v.podY, p.z))) ++f.failed;
        say("先放 1 个村民认中心床，10 秒后放剩下的");
        f.bedsDue = true;
        after(200, [this, &v, &f, gen] { fillStep(v, f, gen); });
        return;
    }
    after(100, [this, &v, &f, gen] { fillStep(v, f, gen); });
}

// 12-05 second trial: flown off mid-fill, the villagers left were skipped without a word and only counted at the end. Now
// the fill stops the moment the player is away and says so, waits, says when it goes on, and skips none: one villager each
// 5 seconds while the player is by the village.
void Sites::fillStep(Layout const& v, Fill& f, int gen) {
    if (gen != f.gen || !f.filling) return;
    if (!near(mW.player(), v.zone)) {
        if (!f.away) {
            f.away = true;
            say(std::format("人走远了，先停下，回{}旁边接着放", v.place));
        }
        after(20, [this, &v, &f, gen] { fillStep(v, f, gen); });
        return;
    }
    if (f.away) {
        f.away = false;
        say("回来了，接着放");
    }
    if (f.bedsDue) {
        f.bedsDue = false;
        reportCenterBed(v);
        placeBeds(v);
        auto const& p = v.pods[f.first];
        cmd(std::format("setblock {} {} {} brewing_stand", p.x, v.podY, p.wz));
    } else if (!f.todo.empty()) {
        int i = f.todo.front();
        f.todo.erase(f.todo.begin());
        auto const& p = v.pods[i];
        cmd(std::format("setblock {} {} {} brewing_stand", p.x, v.podY, p.wz));
        if (!cmd(std::format("summon villager {} {} {} 0 0 minecraft:spawn_cleric", p.x, v.podY, p.z))) ++f.failed;
    }
    if (!f.todo.empty()) {
        after(100, [this, &v, &f, gen] { fillStep(v, f, gen); });
        return;
    }
    // All placed: read how many are in a second later and say it as it is.
    after(20, [this, &v, &f, gen] {
        if (gen != f.gen) return;
        f.filling = false;
        int in    = villagersIn(v);
        if (in >= f.target) {
            say(std::format("{} 个村民放完了，输 {} 让他们上班", f.target, v.work));
        } else {
            say(std::format("{}现在 {} 个村民，少了 {} 个", v.place, in, f.target - in));
            say(std::format("再输 {}{} 补上", v.fill, f.target));
        }
        if (auto then = std::move(f.then)) then();
    });
}

// Every bed but the centre bed, where none stands yet (setblock on a bed that is there would fail and say so).
void Sites::placeBeds(Layout const& v) {
    for (std::size_t b = 1; b < v.beds.size(); ++b) {
        if (mW.block({v.beds[b].x, v.bedY, v.beds[b].z}) == "minecraft:bed") continue;
        cmd(std::format("setblock {} {} {} {}", v.beds[b].x, v.bedY, v.beds[b].z, data::kBedBlock));
    }
}

// New in the mod: read from the game whether the centre bed got claimed in those 10 seconds.
void Sites::reportCenterBed(Layout const& v) {
    auto cb = mW.centerBed({v.cx, v.bedY, v.cz});
    if (!cb.claimed) {
        return say("中心床没认上，放完先看 /vv info 的中心");
    }
    if (!cb.villageCenter) return say("中心床认上了");
    auto const& c = *cb.villageCenter;
    if (c.x == v.cx && c.z == v.cz) return say(std::format("中心床认上了，中心在床头 ({}, {}, {})", c.x, c.y, c.z));
    say(std::format("中心床认上了，但中心在 ({}, {}, {})，不在床头 ({}, {})", c.x, c.y, c.z, v.cx, v.cz));
}

// ---------- test village ----------

int Sites::tVillagers() const { return villagersIn(testLayout()); }

std::string Sites::tLabel() const {
    char const* kill = mInstant ? "一刷出来就清掉" : mKill == "fire" ? "水推到营火上烧" : mKill == "soul" ? "水推到灵魂营火上烧" : "水推进岩浆";
    return std::format("村民 {}｜平台 {}｜{}", tVillagers(), platName(2 * mPlat + 1, mWet), kill);
}

void Sites::removeVillagers(int n) { removeVillagersIn(testLayout(), n); }

void Sites::tFill(int n, std::optional<Vec3> src) {
    if (near(where(src), "t") && !mTFill.filling) mNotified = false;
    fillVillagers(testLayout(), mTFill, n, src, {});
}

void Sites::tWork() {
    int t = mW.timeOfDay();
    for (int w : SHIFTS) {
        int left = ((w - t) % 24000 + 24000) % 24000;
        if (left > 0 && left <= LEAD) return say(std::format("离上班只剩 {} 秒，不拨了", (left + 19) / 20));
    }
    int best = 1 << 30;
    for (int c : SHIFTS) {
        int d = ((c - LEAD - t) % 24000 + 24000) % 24000;
        if (d == 0) d = 24000;
        best = std::min(best, d);
    }
    if (cmd(std::format("time add {}", best))) say("时间拨好了，15 秒后上班");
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
    s.blocks = mBlocks;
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
    if (r.blocks) {
        // T9: every T9 segment so far added up, one row per stop (the last row has them all).
        int  segs = 0;
        auto st   = blockReport(&segs);
        auto t9   = toJson(st);
        t9["kind"]     = "t9";
        t9["segments"] = segs;
        t9["day"]      = mW.today();
        t9["at"]       = mW.clock();
        mW.append("tests", t9);
    }
    if (!silent) say(tLineShort(r));
}

void Sites::tStart(std::optional<Vec3> src) {
    if (!near(where(src), "t")) return say("人不在测试村旁边，先输 go_t");
    if (mBlocks && !mInstant) return say("这段要一刷出来就清掉，先输 t_instant");
    if (mSeg) tStop(false);
    if (mBlocks) {
        loadResults(); // T9 adds up with the T9 segments already stored
        mSeg = newSeg("T9｜" + tLabel());
        say(std::format("开始计时：{} 个村民，摆了方块，刷出来就清掉", tVillagers()));
    } else {
        mSeg = newSeg(tLabel());
        say(std::format("开始计时：{} 个村民，{}，{}", tVillagers(), platShort(mSeg->size, mSeg->wet), mInstant ? "刷出来就清掉" : killWord(mKill)));
    }
    board(true);
}

void Sites::tShow() {
    loadResults();
    std::vector<std::string> rows;
    for (auto const& r : mResults) rows.push_back(tLineShort(r));
    if (mSeg) rows.push_back(tLineShort(summarize(*mSeg, now(), mW.clock())) + "，还在计时");
    loadLong();
    if (rows.empty()) {
        say("测试村还没计过时");
        return say("自动跑现在" + autoSpan());
    }
    say(std::format("测试村结果一共 {} 段：", rows.size()));
    say("自动跑现在" + autoSpan());
    for (std::size_t i = 0; i < rows.size(); ++i) say(std::format("{}. {}", i + 1, rows[i]));
    say(centerVerdict(mResults, TX, TZ));
    int  segs = 0;
    auto st   = blockReport(&segs);
    if (segs) {
        for (auto const& line : blockLines(st, segs)) say(line);
    }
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
        say("铁傀儡一刷出来就清掉");
    } else {
        say("铁傀儡照常处死");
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
    mTFill.filling = false;
    mNotified = false;
    mSeen     = false;
    mBlocks   = false;
    mT8.reset();
    ++mTFill.gen; // villagers still waiting to be placed are dropped
    clearGolems();
}

// Gold map: only the platform's stone bricks turn into gold.
void Sites::markGold(int x, int y, int z) {
    if (mW.block({x, y, z}) == "minecraft:stone_bricks") mW.run(std::format("setblock {} {} {} gold_block", x, y, z));
}

// ---------- T9: which blocks also stop the 8 cells around them (12-04) ----------
// The dry 19x19 platform with 6 kinds of block plus glass and a blank, 3 spots each (the layout is in mkpack.py).
// Golems are counted by column, whatever the height: one standing on top of glowstone counts for the glowstone's own cell.

void Sites::tBlocks() {
    if (mSeg) tStop(false);
    runQuiet(data::kT9Build);
    mPlat   = 9;
    mWet    = false;
    mBlocks = true;
    say(mInstant ? "方块摆好了，输 t_start" : "方块摆好了，先输 t_instant，再 t_start");
}

void Sites::blocksGone() {
    if (mSeg && mSeg->blocks) {
        mSeg->note = (mSeg->note.empty() ? "" : mSeg->note + "；") + "方块拆了";
        tStop(false);
    }
    mBlocks = false;
}

BlockStats Sites::blockReport(int* segments) const {
    std::map<std::pair<int, int>, int> cols;
    int                                n = 0;
    auto add = [&](std::map<std::pair<int, int>, int> const& c) {
        for (auto const& [k, v] : c) cols[k] += v;
        ++n;
    };
    for (auto const& r : mResults) {
        if (r.blocks) add(r.cols);
    }
    if (mSeg && mSeg->blocks) add(mSeg->cols);
    if (segments) *segments = n;
    std::vector<BlockSpot> spots;
    for (auto const& b : data::kT9Spots) spots.push_back({b.kind, b.x - TX, b.z - TZ});
    return blockStats(cols, spots, data::kT9Names, data::kT9Blank);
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
    mBlocks = false;
    if (cfg.vill) {
        int have = tVillagers();
        if (have < cfg.vill) {
            say(std::format("现在 {} 个村民，这段要 {} 个，自动跑停了，先输 t_v30", have, cfg.vill));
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
        say(std::format("拆了中心床 ({}, {}, {})，30 秒后开始计", data::kBeds[0].x, data::kBedY, data::kBeds[0].z));
    }
    return true;
}

void Sites::autoStart(char which, std::optional<Vec3> src) {
    if (mAuto) return say("正在自动跑，要重来先输 t_auto_stop");
    if (mHAuto) return say("小村正在自动跑，先输 h_auto_stop");
    if (mWAuto) return say("T14 正在自动跑，先输 t14_auto_stop");
    if (mBusy) return say("金块图还在放，放完再输");
    if (!atStand(where(src))) return say("人不在看台，先输 go_t");
    if (mTFill.filling) return say("还在放村民，放完再输");
    std::vector<Cfg> list;
    if (which == 'a') {
        // 12-05: a soul campfire segment after each campfire one (30 and 10 villagers).
        list = {
            {"T4", 30, "lava", true, 19, false},
            {"T6", 30, "fire", true, 19, false},
            {"T6", 30, "soul", true, 19, false},
            {"T4", 20, "lava", true, 19, false},
            {"T4", 10, "lava", true, 19, false},
            {"T6", 10, "fire", true, 19, false},
            {"T6", 10, "soul", true, 19, false},
        };
    } else if (which == 'b') {
        list.push_back({"T5", 0, "lava", true, 19, true});
        for (int s : data::kSizes) list.push_back({"T5", 0, "lava", false, s, true});
    } else {
        list.push_back({"T7", 0, "lava", true, 19, true, true, 30 * 20});
    }
    if (!centerBedThere()) {
        return say(
            which == 'c' ? "中心床拆过了，要再测先 t_clear、t_build 重搭"
                         : "中心床拆过了，中心变了，先 t_clear、t_build 重搭"
        );
    }
    int v = tVillagers();
    if (v < (which == 'a' ? 30 : 10)) {
        return say(std::format("现在 {} 个村民，{}，先输 t_v30", v, which == 'a' ? "要 30 个" : "至少要 10 个"));
    }
    if (mSeg) tStop(false);
    loadLong();
    cmd("weather clear");
    cmd("gamerule doweathercycle false");
    mAuto = Auto{which, std::move(list), 0, 1, now(), std::nullopt};
    if (!applyCfg(mAuto->list[0])) {
        mAuto.reset();
        return;
    }
    if (!mSeen) mAuto->phase = 0;
    say(std::format("自动跑开始：{}，一共 {} 段，{}", planName(which), mAuto->list.size(), autoSpan()));
    if (mAuto->phase == 0) say("等刷出第一只再开始计第 1 段");
    board(true);
}

void Sites::autoBegin() {
    auto& a   = *mAuto;
    auto& cfg = a.list[a.i];
    mSeg      = newSeg(std::format("{}｜{}{}", cfg.id, tLabel(), cfg.breakCenter ? "｜拆了中心床" : ""));
    a.phase   = 2;
    a.t       = now();
    say(std::format("自动跑第 {}/{} 段开始：{}", a.i + 1, a.list.size(), tHead(mSeg->label, mSeg->size, mSeg->wet)));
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
    say(std::format("自动跑完了，{} 段{}，输 t_show 看结果", a.list.size(), a.which == 'b' ? "，平台铺回去了" : ""));
    board(true);
}

void Sites::autoStop() {
    if (!mAuto) return say("没在自动跑");
    if (mSeg) {
        mSeg->note = (mSeg->note.empty() ? "" : mSeg->note + "；") + "中途停了";
        tStop(false);
    }
    mAuto.reset();
    say("自动跑停了，平台没铺回去，要铺回输 t_wet、t_lava、t_real");
    board(true);
}

void Sites::autoTick() {
    if (!mAuto) return;
    auto& a = *mAuto;
    auto  t = now();
    if (!atStand(mW.player())) {
        if (!a.away) {
            a.away = t;
            say("人离开看台了，先暂停，回来接着跑");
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
            say("等了 25 分钟一只没刷，自动跑停了，先看村民上过班没有");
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
    bool  end = s.spawned >= autoN() || t - s.t0 - s.paused >= autoMax();
    if (slowKill(cfg.kill) && !cfg.instant && s.firstT && s.died == 0 && t - *s.firstT > FIRE_GIVEUP) {
        s.note = std::format("{} 3 分钟一只没烧死，这一段作废", killWord(cfg.kill));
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
    if (!near(where(src), "t")) return say("人不在测试村旁边，先输 go_t_top");
    loadResults();
    std::vector<std::string>      order;
    std::map<std::string, Result> last;
    for (auto const& r : mResults) {
        if (r.cells.empty() || !r.size) continue;
        if (!last.contains(r.label)) order.push_back(r.label);
        last[r.label] = r;
    }
    if (order.empty()) return say("还没有金块图，先跑 t_auto_b");
    if (mSeg) tStop(false);
    mBusy    = true;
    bool was = mInstant;
    mInstant = true;
    clearGolems();
    say(std::format("金块图一共 {} 张，每张停 8 秒", order.size()));
    for (std::size_t k = 0; k < order.size(); ++k) {
        Result      r     = last[order[k]];
        std::size_t total = order.size();
        after(40 + k * 160, [this, r, k, total] {
            runAll(r.blocks ? std::span<std::string_view const>(data::kT9Build)
                   : r.wet  ? std::span<std::string_view const>(data::kWet)
                            : platFor(r.size));
            std::set<std::pair<int, int>> uniq(r.cells.begin(), r.cells.end());
            for (auto const& [dx, dz] : r.cells) markGold(TX + dx, P, TZ + dz);
            say(std::format("金块图 {}/{}：{}，刷出 {} 只，金块 {} 格", k + 1, total, tHead(r.label, r.size, r.wet), r.spawned, uniq.size()));
        });
    }
    after(40 + order.size() * 160, [this, was] {
        runAll(data::kWet);
        mWet     = true;
        mPlat    = 9;
        mBlocks  = false;
        mInstant = was;
        mBusy    = false;
        say("金块图放完了，平台铺回去了");
    });
}

// ---------- getting around ----------

void Sites::go(std::string const& zone, std::optional<Vec3> src) {
    auto p = where(src);
    if (!p) return;
    if (!near(p, "r1") && !near(p, "r2") && !near(p, "r3") && !near(p, "r4") && !near(p, "t") && !near(p, "t8") && !near(p, "r7")
        && !near(p, "h") && !near(p, "t14")) {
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
    if (zone == "t_top") return say("到正上空了，往上别超过 y=312");
    if (zone == "t10") return say("到 T10 了，等 3 秒再输 t10_88"); // T10 has no build: each distance places its own outpost
    if (zone == "h") return say("到小村看台了，等 3 秒再输 h_build");
    if (zone == "h_top") return say("到小村正上空了");
    if (zone == "t14") return say("到 T14 看台了，等 3 秒再输 t14_build");
    if (zone == "t14_top") return say("到 T14 正上空了");
    say(std::format("到{}了，等 3 秒再输 {}_build", zone == "t" ? "看台" : " " + up + " ", zone));
}

void Sites::back(std::optional<Vec3> src) {
    auto p     = where(src);
    auto state = mW.load("ifd");
    if (!p || !state || !state->is_object() || !(*state).contains("back") || !(*state)["back"].is_array() || (*state)["back"].size() != 3) {
        return say("没记下原来的位置");
    }
    auto const& b = (*state)["back"];
    if (!mW.run(std::format("tp @s {} {} {}", b[0].get<double>(), b[1].get<double>(), b[2].get<double>()))) return say("传送失败");
    say("回原处了");
}

// ---------- auto run length (12-05) ----------
// Sped up with /vv skip, a segment can afford 100 golems: t_long switches every auto run to 100 golems or 80 minutes,
// once more back to 25 or 20. Kept in ifd.json (with back), so it outlives leaving the world.

void Sites::loadLong() {
    if (mLongLoaded) return;
    mLongLoaded = true;
    auto state  = mW.load("ifd");
    if (state && state->is_object() && state->contains("long") && (*state)["long"].is_boolean()) mLong = (*state)["long"].get<bool>();
}

void Sites::toggleLong() {
    loadLong();
    mLong      = !mLong;
    auto state = mW.load("ifd").value_or(nlohmann::json::object());
    if (!state.is_object()) state = nlohmann::json::object();
    state["long"] = mLong;
    mW.save("ifd", state);
    say((mLong ? "自动跑改成" : "自动跑改回") + autoSpan());
}

int Sites::autoN() const { return mLong ? AUTO_N_LONG : AUTO_N; }

std::uint64_t Sites::autoMax() const { return mLong ? AUTO_MAX_LONG : AUTO_MAX; }

std::string Sites::autoSpan() const { return std::format("每段 {} 只或 {} 分钟", autoN(), autoMax() / (60 * 20)); }

// ---------- monsters on the test platforms (12-06) ----------

void Sites::loadMobs() {
    if (mMobsLoaded) return;
    mMobsLoaded = true;
    auto state  = mW.load("ifd");
    if (state && state->is_object() && state->contains("mobs") && (*state)["mobs"].is_boolean()) mMobs = (*state)["mobs"].get<bool>();
}

void Sites::toggleMobs() {
    loadMobs();
    mMobs      = !mMobs;
    auto state = mW.load("ifd").value_or(nlohmann::json::object());
    if (!state.is_object()) state = nlohmann::json::object();
    state["mobs"] = mMobs;
    mW.save("ifd", state);
    say(mMobs ? std::format("测试村、小村里的怪每秒清掉（打开以来清了 {} 只）", mMobsGone) : "不清怪了，测试村、小村里的怪留着");
}

void Sites::clearMonsters() {
    loadMobs();
    if (!mMobs) return;
    // The test village with T8's runway and T10's outposts east of it, and the small village; never the R sites.
    struct Where {
        char const*       name;
        data::Zone const& z;
    };
    static Where const sites[] = {
        {"T", data::kZone_t8},
        {"H", data::kZone_h },
        {"W", data::kZone_t14}, // T14 (12-09): the fields are grass, monsters spawn there at night
    };
    for (auto const& [name, z] : sites) {
        BlockBox box{
            {z.x,        z.y,        z.z       },
            {z.x + z.dx, z.y + z.dy, z.z + z.dz}
        };
        auto found = mW.monsters(box);
        if (found.empty()) continue;
        std::map<std::string, int> types;
        for (auto const& e : found) {
            mW.remove(e.id);
            auto t = e.type.starts_with("minecraft:") ? e.type.substr(10) : e.type;
            ++types[t.empty() ? std::string("?") : t];
        }
        mMobsGone += static_cast<int>(found.size());
        nlohmann::json rec = {
            {"kind",  "mob_clear"                      },
            {"where", name                             },
            {"n",     static_cast<int>(found.size())   },
            {"types", types                            },
            {"tod",   mW.timeOfDay()                   },
            {"tick",  now()                            },
            {"day",   mW.today()                       },
            {"at",    mW.clock()                       }
        };
        if (std::string_view(name) == "T" && mSeg) rec["seg"] = mSeg->label;
        if (std::string_view(name) == "H" && mHSeg) rec["seg"] = mHSeg->label;
        if (std::string_view(name) == "W" && mWSeg) rec["seg"] = std::string(1, mWSeg->which);
        mW.append("tests", rec);
    }
}

// ---------- T10: how far away another village stays apart (12-05) ----------
// An outpost east of the test village: a villager in a glass cell, a bed on the beds' layer, a brewing stand; the bed 88, 96,
// 100 or 104 blocks east of the centre bed (the iron farm episode's #29 measured 76: joined). Once the outpost villager holds a
// bed and the brewing stand is claimed, the villages around are read and said as they are: how many, the test village's box
// and centre (and what they were before), which village lists the outpost's bed and brewing stand, which bed its villager holds.
// The test village must have every bed claimed first, or the outpost villager may take one of its free beds (#29's setup).
// Nothing is concluded here; a clear is read again 60 seconds later (#11: the centre came back within a minute).

namespace {

constexpr std::uint64_t T10_SETTLE = 5 * 20, T10_WAIT = 120 * 20, T10_AFTER_CLEAR = 60 * 20;

int t10Index(int dist) {
    for (int i = 0; i < static_cast<int>(std::size(data::kT10Dists)); ++i) {
        if (data::kT10Dists[i] == dist) return i;
    }
    return -1;
}

BlockPos toPos(data::Pos const& p) { return {p.x, p.y, p.z}; }

// Where a POI of this kind at this block is listed: the village, and whether someone holds it.
struct PoiPlace {
    VillageSnapshot const* village = nullptr;
    bool                   claimed = false;
};

PoiPlace findPoi(std::vector<VillageSnapshot const*> const& vs, BlockPos const& at, int kind) {
    PoiPlace best;
    for (auto const* v : vs) {
        for (auto const& p : v->pois) {
            bool here = kind == 0 ? bedAt(p.pos, at) : p.pos == at;
            if (p.kind != kind || !here) continue;
            if (!best.village || (p.ownerId && !best.claimed)) best = {v, p.ownerId.has_value()};
        }
    }
    return best;
}

std::optional<BlockPos> bedOf(std::vector<VillageSnapshot const*> const& vs, std::int64_t villager) {
    for (auto const* v : vs) {
        for (auto const& p : v->pois) {
            if (p.kind == 0 && p.ownerId == villager) return p.pos;
        }
    }
    return std::nullopt;
}

VillageSnapshot const* dwellerOf(std::vector<VillageSnapshot const*> const& vs, std::int64_t villager) {
    for (auto const* v : vs) {
        for (auto const& d : v->villagers) {
            if (d.id == villager && d.role >= 0) return v;
        }
    }
    return nullptr;
}

} // namespace

void Sites::t10Place(int dist, std::optional<Vec3> src) {
    int i = t10Index(dist);
    if (i < 0) return say(std::format("不认识的指令：t10_{}", dist));
    if (!inZone(src, "t10")) return say("人不在场地旁边，先输 go_t10");
    if (mT10 && mT10->dist && !mT10->clearedAt) return say(std::format("前哨还在 {} 格，先输 t10_clear", mT10->dist));
    if (mT10 && mT10->clearedAt && !mT10->clearTold) return say("前哨刚拆，读完再放");
    auto vs   = mW.villages();
    auto test = std::find_if(vs.begin(), vs.end(), [](auto const& v) { return holds(v.bounds, {TX, data::kBedY, TZ}); });
    if (test == vs.end()) return say("读不到测试村的村庄，先 t_build、t_v30");
    int have = tVillagers();
    int pods = static_cast<int>(std::size(data::kPods));
    if (have < pods) return say(std::format("测试村现在 {} 个村民，先输 t_v30", have));
    int beds = static_cast<int>(std::count_if(test->pois.begin(), test->pois.end(), [](auto const& p) { return p.kind == 0 && p.ownerId; }));
    int want = static_cast<int>(std::size(data::kBeds));
    if (beds < want) return say(std::format("测试村 {} 张床认了 {} 张，等一会儿再输", want, beds));
    runQuiet(data::kT10Build[i]);
    T10 s;
    s.dist     = dist;
    s.placedAt = now();
    s.before   = *test;
    mT10       = std::move(s);
    say(std::format("前哨放在 {} 格了，认上床再报", dist));
}

void Sites::t10Clear(std::optional<Vec3> src) {
    if (!inZone(src, "t10")) return say("人不在场地旁边，先输 go_t10");
    runQuiet(data::kT10Clear);
    if (!mT10) mT10 = T10{};
    mT10->clearedAt = now();
    mT10->clearTold = false;
    mT10->told      = true;
    say("前哨拆了，60 秒后读一次");
}

void Sites::t10Second() {
    if (!mT10) return;
    auto& s = *mT10;
    if (s.clearedAt) {
        if (!s.clearTold && now() - *s.clearedAt >= T10_AFTER_CLEAR) {
            s.clearTold = true;
            t10Report("cleared");
        }
        return;
    }
    if (!s.dist || s.told) return;
    int  i   = t10Index(s.dist);
    auto all = mW.villages();
    std::vector<VillageSnapshot const*> vs;
    for (auto const& v : all) vs.push_back(&v);
    auto const& pod = data::kT10Pods[i];
    auto        who = mW.entities(VILLAGER, {pod.x + 0.5, static_cast<double>(pod.y), pod.z + 0.5}, 1.2);
    bool        bed = (!who.empty() && bedOf(vs, who.front().id)) || findPoi(vs, toPos(data::kT10Beds[i]), 0).claimed;
    bool        job = findPoi(vs, toPos(data::kT10Jobs[i]), 2).claimed;
    if (bed && job) {
        if (!s.settledAt) s.settledAt = now();
    } else {
        s.settledAt.reset();
    }
    if ((s.settledAt && now() - *s.settledAt >= T10_SETTLE) || now() - s.placedAt >= T10_WAIT) {
        s.told = true;
        t10Report("placed");
    }
}

void Sites::t10Report(char const* phase) {
    auto all = mW.villages();
    std::vector<VillageSnapshot const*> vs;
    for (auto const& v : all) {
        if (inT10Area(v.bounds)) vs.push_back(&v);
    }
    auto testIt = std::find_if(vs.begin(), vs.end(), [](auto const* v) { return holds(v->bounds, {TX, data::kBedY, TZ}); });
    VillageSnapshot const* test = testIt == vs.end() ? nullptr : *testIt;
    auto where = [&](VillageSnapshot const* v) { return v == test ? "测试村" : "另一个村"; };
    auto whereJson = [&](VillageSnapshot const* v) { return v ? nlohmann::json(v == test ? "test" : "other") : nlohmann::json(); };

    bool placed = mT10 && mT10->dist && !mT10->clearedAt;
    int  dist   = mT10 ? mT10->dist : 0;
    if (mT10 && mT10->clearedAt) {
        say(std::format("前哨拆了 {} 秒，这一带 {} 个村庄", (now() - *mT10->clearedAt) / 20, vs.size()));
    } else if (placed) {
        say(std::format("前哨 {} 格，放下 {} 秒后读的，这一带 {} 个村庄", dist, (now() - mT10->placedAt) / 20, vs.size()));
    } else {
        say(std::format("还没放前哨，这一带 {} 个村庄", vs.size()));
    }

    nlohmann::json rec = {
        {"kind",  "t10"                                                       },
        {"phase", phase                                                       },
        {"dist",  dist                                                        },
        {"seconds", mT10 ? (now() - (mT10->clearedAt ? *mT10->clearedAt : mT10->placedAt)) / 20 : 0},
        {"day",   mW.today()                                                  },
        {"at",    mW.clock()                                                  },
    };
    auto villages = nlohmann::json::array();
    for (auto const* v : vs) {
        int beds = 0, dwellers = 0;
        for (auto const& p : v->pois) beds += p.kind == 0 ? 1 : 0;
        for (auto const& d : v->villagers) dwellers += d.role == 0 ? 1 : 0;
        villages.push_back({
            {"test",      v == test                         },
            {"bounds",    boxJson(v->bounds)                },
            {"center",    posJson(boxCenterBlock(v->bounds))},
            {"beds",      beds                              },
            {"villagers", dwellers                          },
        });
    }
    rec["villages"] = villages;

    if (test) {
        say(std::format("测试村盒子 {}，中心 {}", boxText(test->bounds), posText(boxCenterBlock(test->bounds))));
    } else {
        say("读不到测试村的村庄");
    }
    if (mT10 && mT10->before) {
        auto const& b = mT10->before->bounds;
        rec["before"] = {{"bounds", boxJson(b)}, {"center", posJson(boxCenterBlock(b))}};
        if (test && test->bounds == b) {
            say("和放前哨之前一样");
        } else {
            say(std::format("放前哨之前盒子 {}，中心 {}", boxText(b), posText(boxCenterBlock(b))));
        }
    }
    for (auto const* v : vs) {
        if (v != test) say(std::format("另一个村盒子 {}，中心 {}", boxText(v->bounds), posText(boxCenterBlock(v->bounds))));
    }

    if (placed) {
        int  i       = t10Index(dist);
        auto bedHead = toPos(data::kT10Beds[i]);
        auto poiLine = [&](PoiPlace const& p, char const* what) {
            if (!p.village) return std::format("{}没进哪个村", what);
            return std::format("{}{}，算在{}", what, p.claimed ? "有人认了" : "没人认", where(p.village));
        };
        auto bed = findPoi(vs, bedHead, 0);
        auto job = findPoi(vs, toPos(data::kT10Jobs[i]), 2);
        say(poiLine(bed, "前哨的床"));
        say(poiLine(job, "前哨的酿造台"));
        rec["bed"] = {{"in", whereJson(bed.village)}, {"claimed", bed.claimed}};
        rec["job"] = {{"in", whereJson(job.village)}, {"claimed", job.claimed}};
        auto const& pod = data::kT10Pods[i];
        auto        who = mW.entities(VILLAGER, {pod.x + 0.5, static_cast<double>(pod.y), pod.z + 0.5}, 1.2);
        if (who.empty()) {
            say("前哨村民不见了");
            rec["villager"] = {{"found", false}};
        } else {
            auto id   = who.front().id;
            auto held = bedOf(vs, id);
            auto in   = dwellerOf(vs, id);
            if (!held) {
                say("前哨村民没认床");
            } else if (bedAt(*held, bedHead)) {
                say("前哨村民认的是前哨那张床");
            } else {
                say(std::format("前哨村民认的床在 {}", posText(*held)));
            }
            say(in ? std::format("前哨村民算在{}的村民里", where(in)) : std::string("前哨村民哪个村都不算"));
            rec["villager"] = {{"found", true}, {"bed", held ? posJson(*held) : nlohmann::json()}, {"in", whereJson(in)}};
        }
    }
    mW.append("tests", rec);
}

// ---------- small village: T12 platform height, T13 floor material (12-05) ----------
// The test village cannot move its platform: its beds and villager pods sit right under it. The small village has the centre
// bed alone in the middle and the other 19 beds and 10 pods 10+ blocks east (outside the 17x17), so a 17x17 platform can go on
// any layer the golems spawn on. Every layer leaves the same 12 cells open around the centre bed (277 cells to spawn on).
// T12 runs the seven layers one by one (feet 6, 4, 2 below the bed, level, 2, 4, 6 above), T13 one floor of six patches at
// the user's height (platform 4 above the bed). Golems are taken away as they spawn; nothing is concluded here.

namespace {

constexpr int           H_FLOOR = 7;                 // hLay: the T13 floor (0..6 are the T12 layers)
constexpr std::uint64_t H13_MAX = 240 * 60 * 20;     // T13 stops at four hours of game time even short of the sample line

bool inSmall(Vec3 const& l) {
    return in(l.x, data::kHX - 12, data::kHX + 22) && in(l.z, data::kHZ - 12, data::kHZ + 12) && in(l.y, data::kHBedY - 12, data::kHBedY + 12);
}

bool inHole(int x, int z) { return x >= data::kHHole.x1 && x <= data::kHHole.x2 && z >= data::kHHole.z1 && z <= data::kHHole.z2; }

int holeCells() { return (data::kHHole.x2 - data::kHHole.x1 + 1) * (data::kHHole.z2 - data::kHHole.z1 + 1); }

std::string hLabel(int what) {
    if (what == H_FLOOR) return "T13｜地板";
    int k = data::kHFeet[what];
    if (k == 0) return "T12｜脚和床平齐";
    return std::format("T12｜脚比床{} {} 格", k < 0 ? "低" : "高", std::abs(k));
}

int hWhat(std::string const& label) {
    for (int i = 0; i <= H_FLOOR; ++i) {
        if (hLabel(i) == label) return i;
    }
    return -1;
}

std::string spaced(std::string label) {
    std::string const bar = "｜";
    for (auto at = label.find(bar); at != std::string::npos; at = label.find(bar, at)) label.replace(at, bar.size(), " ");
    return label;
}

std::vector<FloorPatch> hPatches() {
    std::vector<FloorPatch> out;
    for (auto const& p : data::kHPatches) out.push_back({p.kind, p.x1 - data::kHX, p.z1 - data::kHZ, p.x2 - data::kHX, p.z2 - data::kHZ});
    return out;
}

int floorCells() {
    int n = 0;
    for (auto const& p : data::kHPatches) n += (p.x2 - p.x1 + 1) * (p.z2 - p.z1 + 1);
    return n;
}

} // namespace

bool Sites::atSmallStand(std::optional<Vec3> l) const {
    return l && (dist(*l, data::kGo_h.at) <= 6 || dist(*l, data::kGo_h_top.at) <= 6);
}

void Sites::hReset() {
    if (mHAuto) {
        mHAuto.reset();
        say("小村重搭或拆了，自动跑停了");
    }
    if (mHSeg) hStop(true);
    mHFill.filling = false;
    ++mHFill.gen; // villagers still waiting to be placed are dropped
    mHSeen  = false;
    mHLaid  = -1;
    mHSegOn = -1;
    hClearGolems();
}

void Sites::hLay(int what) {
    runQuiet(what < 0 ? std::span<std::string_view const>(data::kHOff)
             : what == H_FLOOR ? std::span<std::string_view const>(data::kHFloor)
                               : data::kHLevel[what]);
    mHLaid = what;
}

// Golems and cats on the small village go (cats can stand on a platform; the next layer starts clean).
void Sites::hClearGolems() {
    for (auto const& e : mW.entities(GOLEM, {data::kHX + 0.5, static_cast<double>(data::kHBedY), data::kHZ + 0.5}, 32)) {
        if (inSmall(e.pos)) mW.remove(e.id);
    }
    runQuiet(data::kHCatsOff);
}

// What the game says about the small village: centre, beds, claims, villagers. Said 10 seconds after the villagers are in,
// and again on h_read.
void Sites::hRead() {
    BlockPos       head{data::kHX, data::kHBedY, data::kHZ};
    nlohmann::json rec = {
        {"kind", "h_read"   },
        {"day",  mW.today() },
        {"at",   mW.clock() },
    };
    auto vs = mW.villages();
    auto it = std::find_if(vs.begin(), vs.end(), [&](auto const& v) { return holds(v.bounds, head); });
    if (it == vs.end()) {
        say("读不到小村的村庄");
        rec["found"] = false;
        return mW.append("tests", rec);
    }
    auto c        = boxCenterBlock(it->bounds);
    int  beds     = 0, claimed = 0, dwellers = 0;
    bool centreOk = false;
    for (auto const& p : it->pois) {
        if (p.kind != 0) continue;
        ++beds;
        claimed += p.ownerId ? 1 : 0;
        if (bedAt(p.pos, head) && p.ownerId) centreOk = true;
    }
    for (auto const& d : it->villagers) dwellers += d.role == 0 ? 1 : 0;
    int want = static_cast<int>(std::size(data::kHBeds));
    if (c.x == data::kHX && c.z == data::kHZ) {
        say(std::format("小村中心在床头 ({}, {}, {})", c.x, c.y, c.z));
    } else {
        say(std::format("小村中心在 ({}, {}, {})，不在床头 ({}, {})", c.x, c.y, c.z, data::kHX, data::kHZ));
    }
    if (!centreOk) say("小村中心床没人认");
    say(std::format("小村 {} 张床，认了 {} 张", beds, claimed));
    say(std::format("小村村民 {} 个", dwellers));
    if (beds < want) say(std::format("床还不到 {} 张，过一会儿输 h_read 再看", want));
    rec["found"]       = true;
    rec["bounds"]      = boxJson(it->bounds);
    rec["center"]      = posJson(c);
    rec["centerOnBed"] = c.x == data::kHX && c.z == data::kHZ;
    rec["centerBed"]   = centreOk;
    rec["beds"]        = beds;
    rec["claimed"]     = claimed;
    rec["villagers"]   = dwellers;
    mW.append("tests", rec);
}

// Every golem here goes as it spawns. While a segment runs, it is counted by its feet: the block column (for T13's patches
// and the gold maps) and the feet height (on the platform or not).
void Sites::hSpawn(std::int64_t id, Vec3 const& l) {
    mHSeen       = true;
    bool counted = mHSeg && !(mHAuto && mHAuto->away);
    if (counted) {
        auto& s = *mHSeg;
        ++s.spawned;
        if (!s.firstT) s.firstT = now();
        int bx = static_cast<int>(std::floor(l.x)), bz = static_cast<int>(std::floor(l.z));
        int fy = static_cast<int>(std::floor(l.y + 0.01));
        int dx = bx - data::kHX, dz = bz - data::kHZ;
        ++s.rings[std::max(std::abs(dx), std::abs(dz))];
        ++s.ys[fy];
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
        bool on = false;
        if (mHSegOn == H_FLOOR) {
            ++s.cols[{dx, dz}];
            bool patch = std::any_of(std::begin(data::kHPatches), std::end(data::kHPatches), [&](auto const& p) {
                return bx >= p.x1 && bx <= p.x2 && bz >= p.z1 && bz <= p.z2;
            });
            on = patch && (fy == data::kHFloorY || fy == data::kHFloorY + 1); // on a bottom slab the feet stay in the floor's block
            if (!mHFloorTold && hFloorReport(nullptr).enough) {
                mHFloorTold = true;
                say("T13 样本够了");
            }
        } else if (mHSegOn >= 0) {
            int py = data::kHPlatY[mHSegOn];
            on     = fy == py + 1 && std::max(std::abs(dx), std::abs(dz)) <= 8 && !inHole(bx, bz);
            if (on) {
                if (s.cells.size() < 120u) s.cells.emplace_back(dx, dz);
                markGold(bx, py, bz);
            }
        }
        if (!on) ++s.outside;
    }
    mW.remove(id);
}

void Sites::hLoad() {
    if (mHLoaded) return;
    mHLoaded = true;
    if (auto v = mW.load("hamlet"); v && v->is_array()) {
        std::vector<Result> stored;
        for (auto const& j : *v) stored.push_back(resultFromJson(j));
        stored.insert(stored.end(), mHResults.begin(), mHResults.end());
        mHResults = std::move(stored);
    }
}

void Sites::hStop(bool silent) {
    if (!mHSeg) {
        if (!silent) say("小村没在计时");
        return;
    }
    mHSeg->t1 = now();
    hLoad();
    auto r = summarize(*mHSeg, now(), mW.clock());
    mHResults.push_back(r);
    nlohmann::json arr = nlohmann::json::array();
    for (auto const& x : mHResults) arr.push_back(toJson(x));
    mW.save("hamlet", arr);
    bool floor  = mHSegOn == H_FLOOR;
    auto rec    = toJson(r);
    rec["kind"] = floor ? "t13" : "t12";
    rec["day"]  = mW.today();
    rec["n"]    = mHSeg->n;
    if (floor) {
        rec["floorY"] = data::kHFloorY;
        rec["area"]   = floorCells();
    } else if (mHSegOn >= 0) {
        rec["foot"]  = data::kHFeet[mHSegOn];
        rec["platY"] = data::kHPlatY[mHSegOn];
        rec["area"]  = 17 * 17 - holeCells();
    }
    mW.append("tests", rec);
    mHSeg.reset();
    mHSegOn = -1;
    if (floor) {
        // T13: every T13 segment so far added up, one row per stop (the last row has them all).
        int  segs = 0;
        auto st   = hFloorReport(&segs);
        auto j    = toJson(st);
        j["kind"]     = "t13_floor";
        j["segments"] = segs;
        j["day"]      = mW.today();
        j["at"]       = mW.clock();
        mW.append("tests", j);
    }
    if (!silent) say(hLineShort(r));
}

FloorStats Sites::hFloorReport(int* segments) const {
    std::map<std::pair<int, int>, int> cols;
    int                                n   = 0;
    auto                               add = [&](std::map<std::pair<int, int>, int> const& c) {
        for (auto const& [k, v] : c) cols[k] += v;
        ++n;
    };
    for (auto const& r : mHResults) {
        if (hWhat(r.label) == H_FLOOR) add(r.cols);
    }
    if (mHSeg && mHSegOn == H_FLOOR) add(mHSeg->cols);
    if (segments) *segments = n;
    auto patches = hPatches();
    return floorStats(cols, patches, data::kHFloorNames, data::kHFloorRef);
}

void Sites::hAutoStart(char which, std::optional<Vec3> src) {
    if (mHAuto) return say("小村正在自动跑，要重来先输 h_auto_stop");
    if (mAuto) return say("测试村正在自动跑，先输 t_auto_stop");
    if (mWAuto) return say("T14 正在自动跑，先输 t14_auto_stop");
    if (mHBusy) return say("金块图还在放，放完再输");
    if (!atSmallStand(where(src))) return say("人不在小村看台，先输 go_h");
    if (mHFill.filling) return say("还在放村民，放完再输");
    auto const& v    = smallLayout();
    int         have = villagersIn(v);
    if (have < static_cast<int>(v.pods.size())) return say(std::format("小村现在 {} 个村民，先输 h_v10", have));
    hLoad();
    if (which == 'b' && hFloorReport(nullptr).enough) return say("T13 样本已经够了，要重测先输 h_forget");
    if (mHSeg) hStop(false);
    loadLong();
    cmd("weather clear");
    cmd("gamerule doweathercycle false");
    std::vector<int> list;
    if (which == 'a') {
        for (int i = 0; i < static_cast<int>(std::size(data::kHFeet)); ++i) list.push_back(i);
    } else {
        list.push_back(H_FLOOR);
    }
    mHAuto = HAuto{which, std::move(list), 0, mHSeen ? 1 : 0, now(), std::nullopt};
    hLay(mHAuto->list[0]);
    hClearGolems();
    say(which == 'a' ? std::format("自动跑开始：T12，平台七个高度，一共 7 段，{}", autoSpan())
                     : std::string("自动跑开始：T13，地板六种，一共 1 段，样本够了自己停"));
    if (mHAuto->phase == 0) say("等刷出第一只再开始计第 1 段");
    board(true);
}

void Sites::hAutoBegin() {
    auto&   a    = *mHAuto;
    int     what = a.list[a.i];
    Segment s;
    s.n     = ++mHSegN;
    s.label = hLabel(what);
    s.t0    = now();
    s.cap   = 1;
    s.real  = false;
    s.size  = 17;
    s.wet   = false;
    mHSeg   = std::move(s);
    mHSegOn = what;
    a.phase = 2;
    a.t     = now();
    say(std::format("自动跑第 {}/{} 段开始：{}", a.i + 1, a.list.size(), spaced(mHSeg->label)));
    board(true);
}

void Sites::hAutoTick() {
    if (!mHAuto) return;
    auto& a = *mHAuto;
    auto  t = now();
    if (!atSmallStand(mW.player())) {
        if (!a.away) {
            a.away = t;
            say("人离开看台了，先暂停，回来接着跑");
        }
        return;
    }
    if (a.away) {
        auto d = t - *a.away;
        a.away.reset();
        a.t += d;
        if (mHSeg) mHSeg->paused += d;
        say("回到看台了，接着跑");
    }
    if (a.phase == 0) {
        if (mHSeen) {
            hAutoBegin();
        } else if (t - a.t > FIRST_WAIT) {
            mHAuto.reset();
            say("等了 25 分钟一只没刷，自动跑停了，先看村民上过班没有");
        }
        return;
    }
    if (a.phase == 1) {
        if (t - a.t >= SETTLE) hAutoBegin();
        return;
    }
    if (!mHSeg) return;
    auto& s       = *mHSeg;
    auto  elapsed = t - s.t0 - s.paused;
    bool  end     = false;
    if (a.which == 'a') {
        end = s.spawned >= autoN() || elapsed >= autoMax();
    } else if (hFloorReport(nullptr).enough) {
        end = true;
    } else if (elapsed >= H13_MAX) {
        s.note = "到 4 小时了，样本还不够";
        end    = true;
    }
    if (!end) return;
    hStop(false);
    ++a.i;
    if (a.i >= a.list.size()) {
        auto n = a.list.size();
        mHAuto.reset();
        say(std::format("自动跑完了，{} 段，输 h_show 看结果", n));
        return board(true);
    }
    hLay(a.list[a.i]);
    hClearGolems();
    a.phase = 1;
    a.t     = t;
}

void Sites::hAutoStop() {
    if (!mHAuto) return say("没在自动跑");
    if (mHSeg) {
        mHSeg->note = (mHSeg->note.empty() ? "" : mHSeg->note + "；") + "中途停了";
        hStop(false);
    }
    mHAuto.reset();
    say("自动跑停了");
    board(true);
}

void Sites::hShow() {
    hLoad();
    std::vector<std::string> rows;
    for (auto const& r : mHResults) rows.push_back(hLineShort(r));
    if (mHSeg) rows.push_back(hLineShort(summarize(*mHSeg, now(), mW.clock())) + "，还在计时");
    loadLong();
    if (rows.empty()) {
        say("小村还没计过时");
        return say("自动跑现在" + autoSpan());
    }
    say(std::format("小村结果一共 {} 段：", rows.size()));
    say("自动跑现在" + autoSpan());
    for (std::size_t i = 0; i < rows.size(); ++i) say(std::format("{}. {}", i + 1, rows[i]));
    int  segs = 0;
    auto st   = hFloorReport(&segs);
    if (segs) {
        for (auto const& line : floorLines(st, segs, data::kHFloorRef)) say(line);
    }
}

// Gold maps of the small village: each layer (and the floor) laid again with gold where golems spawned, 8 seconds each.
void Sites::hMaps(std::optional<Vec3> src) {
    if (mHAuto) return say("自动跑着呢，跑完再放金块图");
    if (mHBusy) return say("金块图还在放");
    if (!near(where(src), "h")) return say("人不在小村旁边，先输 go_h_top");
    hLoad();
    std::vector<std::string>      order;
    std::map<std::string, Result> last;
    for (auto const& r : mHResults) {
        int w = hWhat(r.label);
        if (w < 0 || (w == H_FLOOR ? r.cols.empty() : r.cells.empty())) continue;
        if (!last.contains(r.label)) order.push_back(r.label);
        last[r.label] = r;
    }
    if (order.empty()) return say("还没有金块图，先跑 h_auto_a");
    if (mHSeg) hStop(false);
    mHBusy  = true;
    int was = mHLaid;
    hClearGolems();
    say(std::format("金块图一共 {} 张，每张停 8 秒", order.size()));
    for (std::size_t k = 0; k < order.size(); ++k) {
        Result      r     = last[order[k]];
        std::size_t total = order.size();
        after(40 + k * 160, [this, r, k, total] {
            int w = hWhat(r.label);
            hLay(w);
            std::set<std::pair<int, int>> uniq;
            if (w == H_FLOOR) {
                for (auto const& [c, n] : r.cols) {
                    int  x = data::kHX + c.first, z = data::kHZ + c.second;
                    bool patch = std::any_of(std::begin(data::kHPatches), std::end(data::kHPatches), [&](auto const& p) {
                        return x >= p.x1 && x <= p.x2 && z >= p.z1 && z <= p.z2;
                    });
                    if (!patch || !uniq.insert(c).second) continue;
                    mW.run(std::format("setblock {} {} {} gold_block", x, data::kHFloorY, z));
                }
            } else {
                for (auto const& [dx, dz] : r.cells) {
                    uniq.insert({dx, dz});
                    markGold(data::kHX + dx, data::kHPlatY[w], data::kHZ + dz);
                }
            }
            say(std::format("金块图 {}/{}：{}，刷出 {} 只，金块 {} 格", k + 1, total, spaced(r.label), r.spawned, uniq.size()));
        });
    }
    after(40 + order.size() * 160, [this, was] {
        hLay(was);
        mHBusy = false;
        say("金块图放完了");
    });
}

// ---------- T14: villagers spread over the village (12-09) ----------
// The user: the platform held by the first bed, the other villagers left at work in different parts of the village
// (fields and the like): does the platform still work? Nothing is concluded here: where each golem stood and what the
// village read as (centre, box, the claim table's first villager) go into tests.jsonl as they are.

namespace {

constexpr int           W_N            = 100;          // golems a segment, or
constexpr std::uint64_t W_MAX          = 80 * 60 * 20; // this long (game time at the stand)
constexpr std::uint64_t W_READ         = 10 * 20;      // the village is read this often
constexpr std::uint64_t W_NOTE         = 60 * 20;      // and written down at least this often
constexpr std::uint64_t W_SETTLE_MAX   = 120 * 20;     // B: wait this long for the moved field to be claimed
constexpr std::uint64_t W_SETTLE_AFTER = 10 * 20;      // then this long before counting
constexpr int           W_TELL         = 5;            // golems off the platform said in chat per segment
constexpr int           W_TRIES        = 8;            // builds and fills at most while the centre keeps leaving the centre bed
constexpr int           W_PUT_GAP      = 40;           // a farmer's bed and composter down, then him this many ticks later
constexpr int           W_CLAIM_MAX    = 15 * 20;      // how long to wait for him to claim them before going on

bool inWide(Vec3 const& l) {
    return in(l.x, data::kWX - 30, data::kWX + 52) && in(l.z, data::kWZ - 28, data::kWZ + 36) && in(l.y, data::kWBedY - 12, data::kWBedY + 16);
}

bool inField(data::Field const& f, int x, int z) { return x >= f.x1 && x <= f.x2 && z >= f.z1 && z <= f.z2; }

// Which field a block column is in; the east field is where it stands now.
std::string fieldAt(int x, int z, bool moved) {
    for (int i = 0; i < static_cast<int>(std::size(data::kWFields)); ++i) {
        if (moved && i == data::kWEast) continue;
        if (inField(data::kWFields[i], x, z)) return std::string(data::kWFields[i].name);
    }
    if (moved && inField(data::kWFar, x, z)) return std::string(data::kWFar.name);
    return {};
}

// Where a golem stood: 平台 (feet on the platform, not in the bed's ring), a field's name, or 别处.
std::string wWhere(int bx, int fy, int bz, bool moved) {
    int  dx   = bx - data::kWX, dz = bz - data::kWZ;
    bool hole = bx >= data::kWHole.x1 && bx <= data::kWHole.x2 && bz >= data::kWHole.z1 && bz <= data::kWHole.z2;
    if (fy == data::kWPlatY + 1 && std::max(std::abs(dx), std::abs(dz)) <= 8 && !hole) return "平台";
    auto f = fieldAt(bx, bz, moved);
    return f.empty() ? std::string("别处") : f;
}

char const* wSegName(char which) { return which == 'a' ? "A（四个区都在初始盒子里）" : "B（东区挪到 40～48 格外）"; }

std::string wLine(nlohmann::json const& r) {
    double sec = r.value("sec", 0.0);
    int    m   = static_cast<int>(sec / 60);
    int    s   = static_cast<int>(std::lround(sec - 60.0 * m));
    auto   out = std::format("T14 {}：{} 分 {} 秒 {} 只，每小时 {}", r.value("label", ""), m, s, r.value("spawned", 0),
                           static_cast<long long>(std::lround(r.value("perHour", 0.0))));
    out += std::format("；平台上 {}", r.value("onPlat", 0));
    if (r.contains("where") && r["where"].is_object()) {
        for (auto const& [k, v] : r["where"].items()) {
            if (k != "平台" && v.get<int>() > 0) out += std::format("、{} {}", k, v.get<int>());
        }
    }
    int reads = r.value("reads", 0);
    if (reads > 0) {
        int onBed = r.value("onBed", 0);
        out += std::format("；中心在床头 {}%", static_cast<int>(std::lround(100.0 * onBed / reads)));
        if (onBed < reads && r.contains("centreAt") && r["centreAt"].is_array() && r["centreAt"].size() == 3) {
            auto const& c = r["centreAt"];
            out += std::format("（最后读到 ({}, {}, {})）", c[0].get<int>(), c[1].get<int>(), c[2].get<int>());
        }
        out += std::format("，段里挪了 {} 次", r.value("centreMoves", 0));
    }
    if (int b = r.value("babies", 0); b > 0) out += std::format("，清掉小村民 {} 个", b);
    if (auto n = r.value("note", std::string()); !n.empty()) out += "，" + n;
    return out;
}

} // namespace

Sites::Layout const& Sites::wideLayout() {
    static Layout const v{data::kWPods, data::kWBeds, data::kWBedY, data::kWPodY, data::kWX, data::kWZ, "t14", "T14 场地", "t14_work", "t14_auto", "t14_v"};
    return v;
}

bool Sites::atWideStand(std::optional<Vec3> l) const {
    return l && (dist(*l, data::kGo_t14.at) <= 6 || dist(*l, data::kGo_t14_top.at) <= 6);
}

int Sites::wMenIn() const {
    int n = 0;
    for (int i = 0; i < static_cast<int>(std::size(data::kWFields)); ++i) {
        auto const& f = mWMoved && i == data::kWEast ? data::kWFar : data::kWFields[i];
        for (auto const& e : mW.entities(VILLAGER, {f.cx + 0.5, static_cast<double>(data::kWBedY), f.cz + 0.5}, 8)) {
            int x = static_cast<int>(std::floor(e.pos.x)), z = static_cast<int>(std::floor(e.pos.z));
            n += inField(f, x, z) ? 1 : 0;
        }
    }
    return n;
}

void Sites::wReset() {
    if (mWAuto) {
        mWAuto.reset();
        say("T14 重搭或拆了，自动跑停了");
    }
    if (mWSeg) wEnd("重搭或拆了，中途停了");
    mWFill.filling = false;
    ++mWFill.gen; // villagers still waiting to be placed are dropped
    mWSeen     = false;
    mWMoved    = false;
    mWMoveDone = false;
    mWFarOk    = 0;
    mWLast     = {};
    for (auto const& e : mW.entities(GOLEM, {data::kWX + 0.5, static_cast<double>(data::kWBedY), data::kWZ + 0.5}, 64)) {
        if (inWide(e.pos)) mW.remove(e.id);
    }
}

// The centre bed's villager first (a cleric, as in the small village); 10 seconds later the fields' beds and composters
// and its brewing stand; then the nine farmers, one every 5 seconds, stopping while the player is away.
void Sites::wFill(std::optional<Vec3> src) {
    auto const& v = wideLayout();
    if (!near(where(src), "t14")) return say("人不在 T14 场地旁边，先输 go_t14");
    if (mWFill.filling) return say("还在放村民，放完再输");
    if (mWAuto) return say("T14 正在自动跑，先输 t14_auto_stop");
    if (podHas(v, 0) || wMenIn() > 0) return say("T14 已经放过村民了，要重来先输 t14_build");
    mWFill.tries = 0;
    wPlace();
}

void Sites::wPlace() {
    auto const& v  = wideLayout();
    mWFill.filling = true;
    mWFill.failed  = 0;
    mWFill.away    = false;
    mWFill.bedsDue = true;
    ++mWFill.tries;
    int  gen       = ++mWFill.gen;
    auto const& p  = v.pods[0];
    if (!cmd(std::format("summon villager {} {} {} 0 0 minecraft:spawn_cleric", p.x, v.podY, p.z))) ++mWFill.failed;
    say(std::format("{}先放 1 个村民认中心床，10 秒后放四个区的床、堆肥桶和 9 个农民",
                    mWFill.tries > 1 ? std::format("第 {} 遍：", mWFill.tries) : std::string()));
    after(200, [this, gen] { wFarmers(gen, 0); });
}

void Sites::wRestart(int gen) {
    if (gen != mWFill.gen) return;
    if (!near(mW.player(), "t14")) {
        if (!mWFill.away) {
            mWFill.away = true;
            say("人走远了，先停下，回 T14 场地旁边接着放");
        }
        after(20, [this, gen] { wRestart(gen); });
        return;
    }
    if (mWFill.away) {
        mWFill.away = false;
        say("回来了，接着放");
    }
    wPlace();
}

// 12-09 first run: in two fills of three a farmer went to the head of the claim table while the villagers were being put in,
// and the centre followed him to his bed in a field. The user wants the run where it stays on the centre bed ("重搭到中心不跳"),
// so the site is built again and the villagers put in again.
void Sites::wRetry(std::string const& where) {
    int tries = mWFill.tries;
    mW.append("tests", nlohmann::json{
                           {"kind",  "t14_retry"},
                           {"try",   tries      },
                           {"where", where      },
                           {"last",  false      },
                           {"tick",  now()      },
                           {"day",   mW.today() },
                           {"at",    mW.clock() },
    });
    say(std::format("T14 第 {} 遍放村民时中心跳走了（{}），自动重搭再放第 {} 遍", tries, where, tries + 1));
    runQuiet(data::kWBuild);
    wReset();
    mWFill.tries   = tries;
    mWFill.filling = true; // no t14_v10 or t14_auto in between
    int gen        = mWFill.gen;
    after(60, [this, gen] { wRestart(gen); });
}

// Whether the centre has left the centre bed, or the claim table's first villager has his bed elsewhere (the centre follows
// him, 中心跟随复查.md §2). Says where to; nothing while it holds or before the centre bed is in a village.
std::optional<std::string> Sites::wJump() {
    BlockPos head{data::kWX, data::kWBedY, data::kWZ};
    auto     vs = mW.villages();
    auto     it = std::find_if(vs.begin(), vs.end(), [&](auto const& v) {
        return std::any_of(v.pois.begin(), v.pois.end(), [&](auto const& p) { return p.kind == 0 && bedAt(p.pos, head); });
    });
    if (it == vs.end()) return std::nullopt;
    std::optional<std::int64_t> lead;
    for (auto const& p : it->pois) {
        if (p.ownerId) {
            lead = *p.ownerId;
            break;
        }
    }
    std::optional<BlockPos> bed;
    for (auto const& p : it->pois) {
        if (lead && p.kind == 0 && p.ownerId && *p.ownerId == *lead) bed = p.pos;
    }
    if (bed && !bedAt(*bed, head)) {
        auto f = fieldAt(bed->x, bed->z, true);
        if (f.empty()) f = fieldAt(bed->x, bed->z, false);
        return "名单第一的村民床在" + (f.empty() ? std::string("别处") : f);
    }
    auto c = boxCenterBlock(it->bounds);
    if (c.x != data::kWX || c.z != data::kWZ) return std::format("中心到了 ({}, {}, {})", c.x, c.y, c.z);
    return std::nullopt;
}

bool Sites::wClaimed(BlockPos const& p, int kind) {
    for (auto const& v : mW.villages()) {
        for (auto const& q : v.pois) {
            if (q.kind != kind || !q.ownerId) continue;
            if (kind == 0 ? bedAt(q.pos, p) : (q.pos.x == p.x && q.pos.y == p.y && q.pos.z == p.z)) return true;
        }
    }
    return false;
}

void Sites::wPair(int gen, BlockPos bed, BlockPos job, int waited, std::function<void(bool)> then) {
    if (gen != mWFill.gen) return;
    if (wClaimed(bed, 0) && wClaimed(job, 2)) return then(true);
    if (waited >= W_CLAIM_MAX) return then(false);
    after(20, [this, gen, bed, job, waited, then] { wPair(gen, bed, job, waited + 20, then); });
}

void Sites::wFarmers(int gen, std::size_t next) {
    auto&       f = mWFill;
    auto const& v = wideLayout();
    if (gen != f.gen || !f.filling) return;
    if (!near(mW.player(), "t14")) {
        if (!f.away) {
            f.away = true;
            say("人走远了，先停下，回 T14 场地旁边接着放");
        }
        after(20, [this, gen, next] { wFarmers(gen, next); });
        return;
    }
    if (f.away) {
        f.away = false;
        say("回来了，接着放");
    }
    if (f.bedsDue) {
        f.bedsDue = false;
        f.missed  = 0;
        reportCenterBed(v);
        cmd(std::format("setblock {} {} {} brewing_stand", v.pods[0].x, v.podY, v.pods[0].wz));
        after(100, [this, gen] { wFarmers(gen, 0); });
        return;
    }
    if (next > 0 && f.tries < W_TRIES) {
        if (auto j = wJump()) return wRetry(*j); // no use putting the rest in; the last try is put in in full
    }
    // 12-09 second run: with every bed and composter down at once the game handed them out in its own order (not the
    // nearest), farmers took beds and composters in other fields. So a farmer's own bed and composter go down just before
    // him, with no other free one about, and the next waits till he has claimed both.
    if (next < std::size(data::kWMen)) {
        BlockPos bed{data::kWManBed[next].x, data::kWBedY, data::kWManBed[next].z};
        BlockPos job{data::kWManJob[next].x, data::kWBedY, data::kWManJob[next].z};
        cmd(std::format("setblock {} {} {} {}", bed.x, bed.y, bed.z, data::kBedBlock));
        cmd(std::format("setblock {} {} {} composter", job.x, job.y, job.z));
        after(W_PUT_GAP, [this, gen, next, bed, job] {
            if (gen != mWFill.gen) return;
            auto const& m = data::kWMen[next];
            if (!cmd(std::format("summon villager {} {} {} 0 0 minecraft:become_farmer", m.x, m.y, m.z))) ++mWFill.failed;
            wPair(gen, bed, job, 0, [this, gen, next](bool ok) {
                if (!ok) {
                    ++mWFill.missed;
                    say(std::format("第 {} 个农民 15 秒没认上自己的床和堆肥桶，接着放下一个", next + 1));
                }
                wFarmers(gen, next + 1);
            });
        });
        return;
    }
    for (auto const& b : data::kWRestBeds) cmd(std::format("setblock {} {} {} {}", b.x, data::kWBedY, b.z, data::kBedBlock));
    after(200, [this, gen] {
        if (gen != mWFill.gen) return;
        auto jump = wJump();
        if (jump && mWFill.tries < W_TRIES) return wRetry(*jump);
        mWFill.filling = false;
        int  men       = wMenIn();
        bool pod       = podHas(wideLayout(), 0);
        int  want      = static_cast<int>(std::size(data::kWMen));
        say(std::format("放完了：中心床旁边 {} 个牧师，四个区 {} 个农民", pod ? 1 : 0, men));
        if (!pod || men < want) say(std::format("少了 {} 个，输 t14_build 重来", (pod ? 0 : 1) + want - men));
        say(mWFill.missed == 0 ? std::format("{} 个农民都认上了自己区里的床和堆肥桶", want)
                               : std::format("有 {} 个农民没按时认上自己区里的床和堆肥桶，输 t14_build 重来", mWFill.missed));
        wSample(true);
        if (!jump) return say("输 t14_work 拨到上班，再输 t14_auto");
        mW.append("tests", nlohmann::json{
                               {"kind",  "t14_retry"   },
                               {"try",   mWFill.tries  },
                               {"where", *jump         },
                               {"last",  true          },
                               {"tick",  now()         },
                               {"day",   mW.today()    },
                               {"at",    mW.clock()    },
        });
        say(std::format("T14 试了 {} 遍，中心每遍都跳走了（这遍{}）。要接着跑这个样子输 t14_work、t14_auto，要再试输 t14_build、t14_v10",
                        W_TRIES, *jump));
    });
}

// What the game says about T14's village. The claim table's first villager is the owner of the first claimed POI as the
// game walks the table (中心跟随复查.md §2: the centre is taken from that villager's bed).
void Sites::wSample(bool talk) {
    BlockPos head{data::kWX, data::kWBedY, data::kWZ};
    auto     vs  = mW.villages();
    auto     rec = nlohmann::json{
        {"kind", "t14_read"},
        {"tick", now()     },
        {"day",  mW.today()},
        {"at",   mW.clock()},
    };
    if (mWSeg) rec["seg"] = std::string(1, mWSeg->which);
    rec["moved"] = mWMoved;
    int around   = static_cast<int>(std::count_if(vs.begin(), vs.end(), [](auto const& v) {
        return v.bounds.max.x >= data::kWX - 100 && v.bounds.min.x <= data::kWX + 100 && v.bounds.max.z >= data::kWZ - 100
            && v.bounds.min.z <= data::kWZ + 100;
    }));
    rec["villages"] = around;
    auto it         = std::find_if(vs.begin(), vs.end(), [&](auto const& v) {
        return std::any_of(v.pois.begin(), v.pois.end(), [&](auto const& p) { return p.kind == 0 && bedAt(p.pos, head); });
    });
    if (it == vs.end()) it = std::find_if(vs.begin(), vs.end(), [&](auto const& v) { return holds(v.bounds, head); });
    if (it == vs.end()) {
        if (talk) say("读不到 T14 的村庄");
        rec["found"] = false;
        if (mWLast.key != "none" || talk || now() - mWLast.at >= W_NOTE) {
            mW.append("tests", rec);
            mWLast.at = now();
        }
        mWLast.key = "none";
        return;
    }
    auto         c    = boxCenterBlock(it->bounds);
    std::int64_t lead = 0;
    for (auto const& p : it->pois) {
        if (p.ownerId) {
            lead = *p.ownerId;
            break;
        }
    }
    std::optional<BlockPos> leadBed;
    bool                    centreBed = false;
    int                     far       = 0;
    for (auto const& p : it->pois) {
        if (p.kind == 0 && p.ownerId && *p.ownerId == lead) leadBed = p.pos;
        if (p.kind == 0 && p.ownerId && bedAt(p.pos, head)) centreBed = true;
        if (p.ownerId && inField(data::kWFar, p.pos.x, p.pos.z)) ++far;
    }
    std::string leadWhere = !leadBed ? std::string("（他没有床）")
                          : bedAt(*leadBed, head) ? std::string("中心床")
                                                  : [&] {
                                                        auto f = fieldAt(leadBed->x, leadBed->z, true);
                                                        if (f.empty()) f = fieldAt(leadBed->x, leadBed->z, false);
                                                        return f.empty() ? std::string("别处") : f;
                                                    }();
    auto st       = villageStats(*it, now());
    bool onBed    = c.x == data::kWX && c.z == data::kWZ;
    rec["found"]  = true;
    rec["bounds"] = boxJson(it->bounds);
    rec["center"] = posJson(c);
    rec["centerOnBed"] = onBed;
    rec["centerBed"]   = centreBed;
    rec["lead"]        = lead;
    rec["leadWhere"]   = leadWhere;
    if (leadBed) rec["leadBed"] = posJson(*leadBed);
    rec["beds"]        = st.beds;
    rec["bedsClaimed"] = st.bedsClaimed;
    rec["jobs"]        = st.jobsites;
    rec["jobsClaimed"] = st.jobsitesClaimed;
    rec["adults"]      = st.adults;
    rec["babies"]      = st.babies;
    rec["worked"]      = st.worked;
    rec["farClaimed"]  = far;
    bool moved       = mWLast.centre && (mWLast.centre->x != c.x || mWLast.centre->y != c.y || mWLast.centre->z != c.z);
    bool leadChanged = mWLast.lead && mWLast.lead != lead;
    if (mWSeg && !(mWAuto && mWAuto->away)) {
        ++mWSeg->reads;
        mWSeg->onBed += onBed ? 1 : 0;
        mWSeg->centreAt = c;
        mWSeg->centreMoves += moved ? 1 : 0;
        mWSeg->leadChanges += leadChanged ? 1 : 0;
    }
    if (moved) {
        say(std::format("T14 中心挪了：({}, {}, {}) → ({}, {}, {})", mWLast.centre->x, mWLast.centre->y, mWLast.centre->z, c.x, c.y, c.z));
    }
    if (leadChanged) say("T14 名单第一的村民换了，他的床在" + leadWhere);
    if (talk) {
        say(onBed ? std::format("T14 中心在床头 ({}, {}, {})", c.x, c.y, c.z)
                  : std::format("T14 中心在 ({}, {}, {})，不在床头 ({}, {})", c.x, c.y, c.z, data::kWX, data::kWZ));
        say(std::format("盒子 {}", boxText(it->bounds)));
        say("名单第一的村民，床在" + leadWhere);
        say(std::format("{} 张床认了 {} 张，堆肥桶和酿造台 {} 个认了 {} 个", st.beds, st.bedsClaimed, st.jobsites, st.jobsitesClaimed));
        say(std::format("成年村民 {} 个，过去一天上过班 {} 个（要 {} 个）", st.adults, st.worked, (st.adults * 3 + 3) / 4));
        if (!centreBed) say("中心床没人认");
        if (around > 1) say(std::format("附近读到 {} 个村庄", around));
    }
    mWLast.farClaimed = far > 0;
    auto key          = std::format("{} {} {} {} {} {} {} {} {}", c.x, c.y, c.z, lead, st.bedsClaimed, st.jobsitesClaimed, st.worked, st.adults,
                                    boxText(it->bounds));
    if (key != mWLast.key || talk || now() - mWLast.at >= W_NOTE) {
        mW.append("tests", rec);
        mWLast.at = now();
    }
    mWLast.key    = key;
    mWLast.centre = c;
    mWLast.lead   = lead;
}

void Sites::wSpawn(std::int64_t id, Vec3 const& l) {
    mWSeen       = true;
    int  bx      = static_cast<int>(std::floor(l.x)), bz = static_cast<int>(std::floor(l.z));
    int  fy      = static_cast<int>(std::floor(l.y + 0.01));
    auto w       = wWhere(bx, fy, bz, mWMoved);
    bool counted = mWSeg && !(mWAuto && mWAuto->away);
    if (counted) {
        auto& s = *mWSeg;
        ++s.spawned;
        s.onPlat += w == "平台" ? 1 : 0;
        ++s.where[w];
        if (w != "平台" && s.told < W_TELL) {
            ++s.told;
            say(std::format("T14 这只刷在{}（{:.1f}, {:.1f}, {:.1f}）", w, l.x, l.y, l.z));
        }
    }
    nlohmann::json rec = {
        {"kind",    "t14_golem"                                 },
        {"pos",     nlohmann::json::array({l.x, l.y, l.z})},
        {"where",   w                                           },
        {"counted", counted                                     },
        {"tick",    now()                                       },
        {"day",     mW.today()                                  },
        {"at",      mW.clock()                                  },
    };
    if (mWSeg) rec["seg"] = std::string(1, mWSeg->which);
    if (mWLast.centre) rec["center"] = posJson(*mWLast.centre);
    mW.append("tests", rec);
    mW.remove(id);
}

// Once a second while the player is by T14: babies go (the village keeps 10 adults), the village is read every 10 seconds,
// cats on the platform go.
void Sites::wSecond() {
    if (!near(mW.player(), "t14")) return;
    BlockPos head{data::kWX, data::kWBedY, data::kWZ};
    for (auto const& v : mW.villages()) {
        if (!holds(v.bounds, head)) continue;
        for (auto const& d : v.villagers) {
            if (!d.baby || !d.loaded || !inWide(d.pos)) continue;
            mW.remove(d.id);
            if (mWSeg) ++mWSeg->babies;
            mW.append("tests", {{"kind", "t14_baby"}, {"pos", nlohmann::json::array({d.pos.x, d.pos.y, d.pos.z})}, {"tick", now()}, {"day", mW.today()}, {"at", mW.clock()}});
        }
    }
    if (now() % W_READ < 20) {
        wSample(false);
        runQuiet(data::kWCatsOff);
    }
}

void Sites::wAutoStart(std::optional<Vec3> src) {
    if (mWAuto) return say("T14 正在自动跑，要重来先输 t14_auto_stop");
    if (mAuto) return say("测试村正在自动跑，先输 t_auto_stop");
    if (mHAuto) return say("小村正在自动跑，先输 h_auto_stop");
    if (!atWideStand(where(src))) return say("人不在 T14 看台，先输 go_t14");
    if (mWFill.filling) return say("还在放村民，放完再输");
    if (mWMoved) return say("东区已经挪远了（B 段跑过），要重跑先输 t14_build");
    int  men = wMenIn();
    bool pod = podHas(wideLayout(), 0);
    if (!pod || men < static_cast<int>(std::size(data::kWMen))) {
        return say(std::format("T14 现在中心床旁边 {} 个、四个区 {} 个村民，先输 t14_v10", pod ? 1 : 0, men));
    }
    if (mWSeg) wEnd("中途停了");
    cmd("weather clear");
    cmd("gamerule doweathercycle false");
    mWAuto = WAuto{0, now(), std::nullopt, std::nullopt};
    say(std::format("T14 自动跑开始：A、B 两段，每段 {} 只或 {} 分钟", W_N, W_MAX / (60 * 20)));
    if (mWSeen) {
        mWAuto->phase = 2;
        wBegin('a');
    } else {
        say("等刷出第一只再开始计 A 段");
    }
}

void Sites::wBegin(char which) {
    WSeg s;
    s.which = which;
    s.t0    = now();
    mWSeg   = s;
    say(std::format("T14 {}段开始", wSegName(which)));
}

void Sites::wEnd(std::string const& note) {
    if (!mWSeg) return;
    auto&  s   = *mWSeg;
    double sec = ticksToSec(now() - s.t0 - s.paused);
    nlohmann::json rec = {
        {"kind",        "t14"                                         },
        {"seg",         std::string(1, s.which)                       },
        {"label",       wSegName(s.which)                             },
        {"sec",         sec                                           },
        {"spawned",     s.spawned                                     },
        {"perHour",     sec > 0 ? s.spawned * 3600.0 / sec : 0.0      },
        {"onPlat",      s.onPlat                                      },
        {"where",       s.where                                       },
        {"reads",       s.reads                                       },
        {"onBed",       s.onBed                                       },
        {"centreMoves", s.centreMoves                                 },
        {"leadChanges", s.leadChanges                                 },
        {"babies",      s.babies                                      },
        {"note",        note                                          },
        {"day",         mW.today()                                    },
        {"at",          mW.clock()                                    },
    };
    if (s.centreAt) rec["centreAt"] = posJson(*s.centreAt);
    wLoad();
    mWResults.push_back(rec);
    mW.save("t14", nlohmann::json(mWResults));
    mW.append("tests", rec);
    say(wLine(rec));
    mWSeg.reset();
}

// Segment B: the east field again 40 to 48 blocks out, its farmers teleported there (their work record goes with them),
// the old field taken away. The spare beds come up first, so the moved farmers can only claim the moved field's beds and
// composters, which go down one pair at a time (as in the fill); the spare beds go back last.
void Sites::wMove() {
    for (auto const& b : data::kWRestBeds) {
        cmd(std::format("fill {} {} {} {} {} {} air", b.x, data::kWBedY, b.z - 1, b.x, data::kWBedY, b.z));
    }
    runAll(data::kWFarBuild);
    auto const& e  = data::kWFields[data::kWEast];
    auto const& to = data::kWFarSpot;
    cmd(std::format("tp @e[type=villager_v2,x={},y={},z={},dx={},dy={},dz={}] {} {} {}", e.x1, data::kWBedY - 1, e.z1, e.x2 - e.x1, 4,
                    e.z2 - e.z1, to.x + 0.5, to.y, to.z + 0.5));
    runQuiet(data::kWEastClear);
    mWMoved    = true;
    mWMoveDone = false;
    mWFarOk    = 0;
    say("东区挪到离中心床 40～48 格了（出了村庄初始盒子），农民传过去了；多出来的床先收起来，新床和堆肥桶一套一套放，等他们认上");
    int gen = mWFill.gen;
    after(W_PUT_GAP, [this, gen] { wFarPlace(gen, 0); });
}

void Sites::wFarPlace(int gen, std::size_t i) {
    if (gen != mWFill.gen) return;
    if (i < std::size(data::kWFarBed)) {
        BlockPos bed{data::kWFarBed[i].x, data::kWBedY, data::kWFarBed[i].z};
        BlockPos job{data::kWFarJob[i].x, data::kWBedY, data::kWFarJob[i].z};
        cmd(std::format("setblock {} {} {} {}", bed.x, bed.y, bed.z, data::kBedBlock));
        cmd(std::format("setblock {} {} {} composter", job.x, job.y, job.z));
        wPair(gen, bed, job, 0, [this, gen, i](bool ok) {
            mWFarOk += ok ? 1 : 0;
            wFarPlace(gen, i + 1);
        });
        return;
    }
    auto const& e   = data::kWFields[data::kWEast];
    auto        put = [this](data::Cell const& b) { cmd(std::format("setblock {} {} {} {}", b.x, data::kWBedY, b.z, data::kBedBlock)); };
    for (auto const& b : data::kWFarRest) put(b);
    for (auto const& b : data::kWRestBeds) {
        if (b.x < e.x1 || b.x > e.x2 || b.z < e.z1 || b.z > e.z2) put(b); // the old east field's went with it
    }
    mWMoveDone = true;
}

void Sites::wAutoTick() {
    if (!mWAuto) return;
    auto& a = *mWAuto;
    auto  t = now();
    if (!atWideStand(mW.player())) {
        if (!a.away) {
            a.away = t;
            say("人离开 T14 看台了，先暂停，回来接着跑");
        }
        return;
    }
    if (a.away) {
        auto d = t - *a.away;
        a.away.reset();
        a.t += d;
        if (a.settled) *a.settled += d;
        if (mWSeg) mWSeg->paused += d;
        say("回到看台了，接着跑");
    }
    if (a.phase == 0) {
        if (mWSeen) {
            a.phase = 2;
            wBegin('a');
        } else if (t - a.t > FIRST_WAIT) {
            mWAuto.reset();
            say("等了 25 分钟一只没刷，自动跑停了，输 t14_read 看上班的人数");
        }
        return;
    }
    if (a.phase == 3) {
        if (!a.settled) {
            if (mWMoveDone || t - a.t >= W_SETTLE_MAX) {
                a.settled = t;
                say(mWMoveDone ? std::format("挪远的东区放好了：{} 个农民认上了新床和堆肥桶，床放回 20 张，10 秒后开始 B 段", mWFarOk)
                               : std::string("两分钟了挪远的东区还没放好，照样开始 B 段"));
            }
        } else if (t - *a.settled >= W_SETTLE_AFTER) {
            a.phase = 4;
            wBegin('b');
        }
        return;
    }
    if (!mWSeg) return;
    auto& s = *mWSeg;
    if (s.spawned < W_N && t - s.t0 - s.paused < W_MAX) return;
    wEnd("");
    if (a.phase == 4) {
        mWAuto.reset();
        say("T14 自动跑完了，输 t14_show 看结果");
        return;
    }
    wMove();
    a.phase           = 3;
    a.t               = t;
    mWLast.farClaimed = false;
}

void Sites::wLoad() {
    if (mWLoaded) return;
    mWLoaded = true;
    if (auto v = mW.load("t14"); v && v->is_array()) {
        std::vector<nlohmann::json> stored(v->begin(), v->end());
        stored.insert(stored.end(), mWResults.begin(), mWResults.end());
        mWResults = std::move(stored);
    }
}

void Sites::wShow() {
    wLoad();
    if (mWResults.empty() && !mWSeg) return say("T14 还没计过时");
    say(std::format("T14 结果一共 {} 段：", mWResults.size() + (mWSeg ? 1 : 0)));
    for (auto const& r : mWResults) say(wLine(r));
    if (mWSeg) {
        auto const& s   = *mWSeg;
        double      sec = ticksToSec(now() - s.t0 - s.paused);
        nlohmann::json now_ = {{"label", wSegName(s.which)}, {"sec", sec}, {"spawned", s.spawned}, {"perHour", sec > 0 ? s.spawned * 3600.0 / sec : 0.0},
                               {"onPlat", s.onPlat}, {"where", s.where}, {"reads", s.reads}, {"onBed", s.onBed}, {"centreMoves", s.centreMoves},
                               {"babies", s.babies}, {"note", "还在计时"}};
        if (s.centreAt) now_["centreAt"] = posJson(*s.centreAt);
        say(wLine(now_));
    }
}

// ---------- R7: trident killer (12-04) ----------
// Laid out from the wiki's trident killer sketch, never built in the game before: which way the piston and observer
// numbers point is not confirmed. After building, the four piston heads are read every tick for three seconds; with none
// moving, the next of four state sets is tried (pistons as documented or reversed, observers as documented or turned round).

void Sites::r7Build() {
    mR7 = R7{mR7.gen + 1};
    std::erase_if(mTags, [](auto const& kv) { return kv.second.where == "R7"; });
    runQuiet(data::kR7Build);
    runQuiet(data::kR7Pistons[0]);
    runQuiet(data::kR7Obs[0]);
    say("R7 搭好了，先看活塞动不动");
    r7Watch(true);
}

void Sites::r7Apply(int combo) {
    int pistons = combo / 2;
    if (pistons != mR7.combo / 2) {
        for (auto const& h : data::kR7Heads) { // a head left out would stay behind as a loose block
            if (mW.block({h.x, data::kR7F, h.z}) == ARM) mW.run(std::format("setblock {} {} {} air", h.x, data::kR7F, h.z));
        }
        runQuiet(data::kR7Pistons[pistons]);
    }
    runQuiet(data::kR7ObsOff);
    runQuiet(data::kR7Obs[combo % 2]);
    mR7.combo = combo;
}

void Sites::r7Watch(bool search) {
    R7::Watch w;
    w.until  = now() + R7_WATCH;
    w.search = search;
    for (int i = 0; i < 4; ++i) {
        w.prev[i]    = mW.block({data::kR7Heads[i].x, data::kR7F, data::kR7Heads[i].z}) == ARM;
        w.prevOut[i] = mW.block({data::kR7Behind[i].x, data::kR7F, data::kR7Behind[i].z}) == ARM;
    }
    mR7.watch = w;
}

void Sites::r7Sample() {
    auto& w = *mR7.watch;
    for (int i = 0; i < 4; ++i) {
        bool arm = mW.block({data::kR7Heads[i].x, data::kR7F, data::kR7Heads[i].z}) == ARM;
        if (arm && !w.prev[i]) ++w.seen[i];
        w.prev[i] = arm;
        bool out = mW.block({data::kR7Behind[i].x, data::kR7F, data::kR7Behind[i].z}) == ARM;
        if (out && !w.prevOut[i]) ++w.out[i];
        w.prevOut[i] = out;
    }
    if (now() >= w.until) r7Verdict();
}

// 12-05: read back each piston's facing_direction with the vanilla testforblock (read only). -1: none of 0..5 matched.
std::string Sites::r7Faces(std::vector<int>* out) const {
    std::vector<std::string> parts;
    for (int i = 0; i < 4; ++i) {
        auto const& p    = data::kR7PistonAt[i];
        int         face = -1;
        for (int n = 0; n < 6 && face < 0; ++n) {
            if (mW.run(std::format("testforblock {} {} {} piston [\"facing_direction\"={}]", p.x, data::kR7F, p.z, n))) face = n;
        }
        if (out) out->push_back(face);
        parts.push_back(std::format("{}{}", data::kR7Sides[i], face < 0 ? std::string("读不到") : std::to_string(face)));
    }
    return join(parts, "、");
}

void Sites::r7Verdict() {
    auto w = *mR7.watch;
    mR7.watch.reset();
    // 12-05 trial: both the documented and the reversed piston numbers came back "moving". A head is now also looked for
    // behind its piston (pushing outward), and the pistons' facing is read back, so the record tells the sets apart.
    std::vector<std::string> still, outward;
    int                      total = 0;
    for (int i = 0; i < 4; ++i) {
        total += w.seen[i];
        if (w.out[i] > 0) outward.emplace_back(data::kR7Sides[i]);
        else if (w.seen[i] < 2) still.emplace_back(data::kR7Sides[i]);
    }
    std::vector<int> faces;
    auto             faceText = r7Faces(&faces);
    double perSec = round1(total / 4.0 / (static_cast<double>(R7_WATCH) / 20));
    auto   record = [&](std::string const& result) {
        mW.append(
            "tests",
            {{"kind", "r7_clock"},
             {"result", result},
             {"pistonFlip", mR7.combo / 2 == 1},
             {"obsFlip", mR7.combo % 2 == 1},
             {"perSec", perSec},
             {"seen", nlohmann::json::array({w.seen[0], w.seen[1], w.seen[2], w.seen[3]})},
             {"outward", nlohmann::json::array({w.out[0], w.out[1], w.out[2], w.out[3]})},
             {"faces", faces},
             {"day", mW.today()},
             {"at", mW.clock()}}
        );
    };
    if (!outward.empty()) {
        record("outward");
        if (w.search && mR7.combo < 3) {
            r7Apply(mR7.combo + 1);
            say(std::format("{}的活塞往外推，换第 {} 种朝向再看", join(outward, "、"), mR7.combo + 1));
            return r7Watch(true);
        }
        say(std::format("{}的活塞往外推", join(outward, "、")));
        return say("活塞朝向读到是 " + faceText);
    }
    if (still.empty()) {
        say(std::format("四个活塞都在动，一秒伸 {} 次", perSec));
        if (w.search && mR7.combo) {
            say(mR7.combo == 1 ? "侦测器反过来才动" : mR7.combo == 2 ? "活塞反过来才动" : "活塞和侦测器都反过来才动");
        }
        if (perSec < 2) say("伸得比半秒一下慢");
        if (w.search) say("活塞朝向读到是 " + faceText);
        if (w.search) say("可以 r7_fire 了");
        return record("moving");
    }
    if (still.size() < 4) {
        say(std::format("{}的活塞没动，输 r7_kick", join(still, "、")));
        return record("partly");
    }
    if (w.search && mR7.combo < 3) {
        r7Apply(mR7.combo + 1);
        say(std::format("活塞没动，换第 {} 种朝向再看", mR7.combo + 1));
        return r7Watch(true);
    }
    if (w.search) {
        r7Apply(0);
        say("四种朝向都没读到活塞在动，换回第一种了，进去看看");
        return record("none");
    }
    say("活塞没动，输 r7_kick");
}

int Sites::r7Tridents() const {
    Vec3 c{data::kR7X + 1.0, data::kR7F + 0.5, data::kR7Z + 1.0};
    return static_cast<int>(mW.entities(TRIDENT, c, 3.0).size());
}

ContainerSum Sites::r7Boxes(bool* trident) const {
    std::vector<BlockPos> locs{
        {data::kR7Chest.x, data::kR7Chest.y, data::kR7Chest.z}
    };
    for (auto const& h : data::kR7Hoppers) locs.push_back({h.x, h.y, h.z});
    std::vector<ContainerRow> rows;
    for (auto const& l : locs) {
        if (auto r = mW.container(l)) {
            if (trident && r->sig.find("minecraft:trident") != std::string::npos) *trident = true;
            rows.push_back({l, *r});
        }
    }
    return sumContainers(rows);
}

void Sites::r7Fire(std::optional<Vec3> src) {
    if (!near(where(src), "r7")) return say("人不在 R7 旁边，先输 go_r7");
    if (mR7.firing) return say("正在射，等一下");
    auto const& d    = data::kR7Disp;
    auto        disp = mW.container({d.x, d.y, d.z});
    if (!disp) return say("读不到发射器，先 r7_build");
    if (disp->sig.find("minecraft:trident") == std::string::npos) {
        // keep: never overwrites what is in slot 0 (an enchanted trident put in by hand stays)
        if (!cmd(std::format("replaceitem block {} {} {} slot.container 0 keep trident 1", d.x, d.y, d.z))) return;
        say("发射器里放了一把普通三叉戟");
    } else {
        say("用发射器里那把三叉戟");
    }
    auto const& r = data::kR7Red;
    if (!cmd(std::format("setblock {} {} {} redstone_block", r.x, r.y, r.z))) return;
    mR7.firing = true;
    after(4, [this, gen = mR7.gen] {
        if (gen != mR7.gen) return;
        mW.run(std::format("setblock {} {} {} air", data::kR7Red.x, data::kR7Red.y, data::kR7Red.z));
    });
    after(60, [this, gen = mR7.gen] {
        if (gen != mR7.gen) return;
        mR7.firing = false;
        r7FireReport();
    });
}

void Sites::r7FireReport() {
    int n = r7Tridents();
    if (n == 1) return say("三叉戟落到井里了，可以 r7_drop 了");
    if (n > 1) return say(std::format("井里有 {} 把三叉戟", n));
    auto const& d    = data::kR7Disp;
    auto        disp = mW.container({d.x, d.y, d.z});
    if (disp && disp->sig.find("minecraft:trident") != std::string::npos) return say("发射器没射出去，看看它朝哪");
    bool inBox = false;
    r7Boxes(&inBox);
    if (inBox) return say("三叉戟被漏斗吸走了");
    say("井里没看到三叉戟，进去看看");
}

void Sites::r7Drop(std::optional<Vec3> src) {
    if (!near(where(src), "r7")) return say("人不在 R7 旁边，先输 go_r7");
    if (mR7.golem) return say(mR7.golem->dead ? "上一只的铁还在数，等一下" : "上一只还没死");
    if (mR7.dropping) return say("正在放，等一下");
    // 12-05 trial: summoned one block up (284) while the heads came and went, the golem sat on the piston heads and never
    // reached the trident. Now the clock is stopped first (observers taken away, the pistons pull back), the golem is put on
    // the pit floor, and the clock goes back on once it stands there. The pit has a lid at kR7Ceil, so it cannot be lifted.
    runQuiet(data::kR7ObsOff);
    mR7.dropping = true;
    say("先停活塞，1 秒后放铁傀儡");
    after(20, [this, gen = mR7.gen] {
        if (gen != mR7.gen) return;
        r7DropIn(gen);
    });
}

void Sites::r7DropIn(int gen) {
    auto clockOn = [this] { runQuiet(data::kR7Obs[mR7.combo % 2]); };
    std::vector<std::string> out;
    for (int i = 0; i < 4; ++i) {
        if (mW.block({data::kR7Heads[i].x, data::kR7F, data::kR7Heads[i].z}) == ARM) out.emplace_back(data::kR7Sides[i]);
    }
    if (!out.empty()) {
        mR7.dropping = false;
        clockOn();
        return say(std::format("{}的活塞头没缩回去，没放，再输 r7_drop", join(out, "、")));
    }
    // Off the centre line on purpose: a whole number would be centred on the block and the golem would stick in the wall.
    Vec3 at{data::kR7X + 0.95, static_cast<double>(data::kR7F), data::kR7Z + 0.95};
    auto base = r7Boxes(nullptr);
    if (!mW.run(std::format("summon iron_golem {:.2f} {} {:.2f}", at.x, data::kR7F, at.z))) {
        mR7.dropping = false;
        clockOn();
        return say("召唤失败");
    }
    std::optional<std::int64_t> id;
    for (auto const& e : mW.entities(GOLEM, at, 2.5)) {
        if (mTags.contains(e.id)) continue;
        id = e.id;
        break;
    }
    if (!id) {
        mR7.dropping = false;
        clockOn();
        return say("召唤了，但没找到那只，计不了时");
    }
    after(20, [this, gen, id = *id, base, clockOn] {
        if (gen != mR7.gen) return;
        mR7.dropping = false;
        auto found   = mW.entities(GOLEM, {data::kR7X + 1.0, static_cast<double>(data::kR7F), data::kR7Z + 1.0}, 3.0);
        auto it      = std::find_if(found.begin(), found.end(), [&](auto const& e) { return e.id == id; });
        clockOn();
        if (it == found.end()) return say("放下去的那只找不到了，计不了时");
        mTags[id] = {"R7", now(), std::nullopt};
        R7::Golem g;
        g.id      = id;
        g.t0      = now();
        g.base    = base;
        g.wet     = mR7.wet;
        mR7.golem = g;
        if (it->pos.y >= data::kR7F + 0.5) say(std::format("铁傀儡没站到井底，脚在 y={:.2f}", it->pos.y));
        say(mR7.wet ? "放好了，活塞开了，泡水的，死了报秒数" : "放好了，活塞开了，干的，死了报秒数");
    });
}

// The hoppers get three seconds to carry the drops down before the chest is read.
void Sites::r7Died(double took, std::string const& cause) {
    mR7.golem->dead = true;
    after(60, [this, gen = mR7.gen, took, cause] {
        if (gen != mR7.gen || !mR7.golem) return;
        auto g = *mR7.golem;
        mR7.golem.reset();
        bool trident = false;
        auto s       = r7Boxes(&trident);
        int  iron    = s.iron - g.base.iron;
        int  poppy   = s.poppy - g.base.poppy;
        say(std::format("R7 {}：{} 秒死，铁锭 {}{}", g.wet ? "泡水" : "干的", took, iron, cause == "projectile" ? "" : "，死因 " + cause));
        if (trident) say("三叉戟进了漏斗或箱子");
        mW.append(
            "tests",
            {{"kind", "r7"},
             {"wet", g.wet},
             {"seconds", took},
             {"cause", cause},
             {"iron", iron},
             {"poppy", poppy},
             {"tridents", r7Tridents()},
             {"pistonFlip", mR7.combo / 2 == 1},
             {"obsFlip", mR7.combo % 2 == 1},
             {"day", mW.today()},
             {"at", mW.clock()}}
        );
    });
}

void Sites::r7Check(std::optional<Vec3> src) {
    if (!near(where(src), "r7")) return say("人不在 R7 旁边，先输 go_r7");
    bool inBox = false;
    r7Boxes(&inBox);
    auto const& d      = data::kR7Disp;
    auto        disp   = mW.container({d.x, d.y, d.z});
    bool        inDisp = disp && disp->sig.find("minecraft:trident") != std::string::npos;
    say(std::format(
        "井里三叉戟 {} 把，{}{}{}",
        r7Tridents(),
        mR7.wet ? "泡水" : "干的",
        inDisp ? "，发射器里还有" : "",
        inBox ? "，漏斗或箱子里有" : ""
    ));
    if (mR7.golem && !mR7.golem->dead) say(std::format("这只丢进去 {} 秒了", ticksToSec(now() - mR7.golem->t0)));
    if (!mR7.watch) r7Watch(false);
}

// ---------- events ----------

void Sites::onGolemSpawn(std::int64_t id, Vec3 const& l) {
    if (mTags.contains(id)) return;
    // T14 before the counter (12-09 third run: count_start at the T14 stand took its golems, the one left alive kept the
    // village's only golem place and nothing more came).
    if (inWide(l)) return wSpawn(id, l);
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
            if (s.blocks) ++s.cols[{bx - TX, bz - TZ}];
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
                if (s.cells.size() < (s.blocks ? 2000u : 120u)) s.cells.emplace_back(bx - TX, bz - TZ); // T9 keeps the whole gold map
                markGold(bx, P, bz);
            } else {
                ++s.outside;
            }
            if (s.blocks && !mBlocksTold && blockReport(nullptr).enough) {
                mBlocksTold = true;
                say("T9 样本够了，可以 t_stop 了");
            }
        } else if (!mSeg && !mNotified && !mAuto) {
            mNotified = true;
            say("刷出第一只了，可以 t_start 了");
        }
        if (mInstant) {
            mW.remove(id);
        } else {
            mTags[id] = {"T", t, counted ? std::optional<int>(mSeg->n) : std::nullopt};
            if (mT8 && mT8->where && mT8->waiting) {
                t8Capture(id, l);
            } else if (mT8 && mT8->where && mT8->since) {
                t8Spawned(id);
            }
        }
    } else if (inSmall(l)) {
        hSpawn(id, l); // small village (12-05)
    }
}

// ---------- R5: lightning rods by the villager under the platform (12-05 second trial) ----------
// The user could not find the rods: they were his to place with setblock. Now each r5_rod does one gap, farthest first:
// a new villager in the lightning cell, the rod, a bolt summoned on its top, a reading of the cell 3 seconds later, the rod
// taken away again. Only vanilla commands; the reading is what stands in the cell.

namespace {
std::string gapName(int gap) { return gap == 0 ? std::string("贴着") : std::format("隔 {} 格", gap); }
constexpr std::uint64_t R5_SETTLE = 20, R5_READ = 3 * 20;
} // namespace

void Sites::r5Rod(std::optional<Vec3> src) {
    if (!inZone(src, "r4")) return say("人不在场地旁边，先输 go_r4");
    if (mR5.busy) return say("这一档还没读完，等它说完");
    auto const& c = data::kR5Cell;
    if (mW.block({c.x, c.y + 2, c.z}) != "minecraft:stone_bricks") return say("测试台还没搭，先输 r4_build");
    int step = mR5.next;
    int gen  = ++mR5.gen;
    mR5.busy = true;
    runQuiet(data::kR5Swap);
    say(std::format("{}：换了新村民，1 秒后放避雷针、劈一下", gapName(data::kR5Gaps[step])));
    after(R5_SETTLE, [this, step, gen] {
        if (gen != mR5.gen) return;
        for (auto c : data::kR5Rod[step]) cmd(std::string(c));
        for (auto c : data::kR5Bolt[step]) cmd(std::string(c));
        after(R5_READ, [this, step, gen] { r5Read(step, gen); });
    });
}

void Sites::r5Read(int step, int gen) {
    if (gen != mR5.gen) return;
    auto const& c    = data::kR5Cell;
    Vec3        feet{c.x + 0.5, static_cast<double>(c.y), c.z + 0.5};
    auto        vill = mW.entities(VILLAGER, feet, 1.5).size();
    auto        wit  = mW.entities("minecraft:witch", feet, 1.5).size();
    int         gap  = data::kR5Gaps[step];
    char const* result = wit ? "witch" : vill ? "villager" : "none";
    say(wit ? std::format("{}：变成女巫了", gapName(gap))
            : vill ? std::format("{}：还是村民", gapName(gap)) : std::format("{}：格子里没读到村民，也没读到女巫", gapName(gap)));
    auto const& r = data::kR5Rods[step];
    mW.append("tests", {{"kind", "r5"}, {"gap", gap}, {"rod", {r.x, r.y, r.z}}, {"villagers", vill}, {"witches", wit},
                        {"result", result}, {"day", mW.today()}, {"at", mW.clock()}});
    runQuiet(data::kR5Unrod[step]);
    mR5.busy = false;
    mR5.next = step + 1;
    if (mR5.next < static_cast<int>(std::size(data::kR5Gaps))) return say(std::format("下一档{}，输 r5_rod", gapName(data::kR5Gaps[mR5.next])));
    mR5.next = 0;
    say("四档做完了");
}

// ---------- T8: what makes a golem stop taking a golem place ----------
// 12-06 evening: with simulation distance 12 the whole runway stayed in the ticking range and the golem kept its place at 128
// blocks and 32 below; killed, the village spawned the next one 65 seconds later. Now holds of 25 minutes each.

namespace {
char const* t8Name(char w) { return w == 'o' ? "出模拟距离" : w == 'l' ? "晚送" : w == 'd' ? "下落" : "远处"; }
char const* t8Key(char w) { return w == 'o' ? "out" : w == 'l' ? "late" : w == 'd' ? "drop" : "far"; }
bool        t8Settles(char w) { return w == 'l' || w == 'd'; } // stands by the village first
bool        listedIn(std::optional<VillageGolems> const& v, std::int64_t id) {
    return v && std::find(v->golems.begin(), v->golems.end(), id) != v->golems.end();
}
} // namespace

void Sites::t8Hold(char where, std::optional<Vec3> src) {
    if (!inZone(src, "t8")) return say("人不在场地旁边，先输 go_t8");
    if (mT8 && mT8->where) return say(std::format("T8 {}那段还在等，先输 t8_stop", t8Name(mT8->where)));
    if (mAuto) return say("正在自动跑，先输 t_auto_stop");
    if (mInstant) return say("现在一刷出来就清掉，先输 t_real");
    auto v = mW.villageAround({TX, data::kBedY, TZ});
    if (!v) return say("读不到测试村的村庄，先 t_build、t_v10");
    if (int n = tVillagers(); n / 10 != 1) return say(std::format("要 10 个村民（名额 1 个），现在 {} 个，先 go_t、t_v10", n));
    if (mW.block({data::kT8CageX, P + 1, TZ}) != "minecraft:glass") return say("跑道还没搭，先输 t8_build");
    if (t8Settles(where) && mW.block({data::kT8PenX, P + 1, TZ}) != "minecraft:glass") {
        return say("跑道是旧的，没有村边的围栏，先输 t8_build");
    }
    if (t8Settles(where)) runQuiet(data::kT8PenFloor); // a drop that never landed leaves it open
    if (!mT8) mT8 = T8{};
    auto& s = *mT8;
    // The golem held from before goes on when the village still lists it and it can be found here.
    if (s.id) {
        bool listed = listedIn(v, s.id);
        auto found  = mW.entities(GOLEM, s.at, 16);
        auto it     = std::find_if(found.begin(), found.end(), [&](auto const& e) { return e.id == s.id; });
        if (listed && it == found.end()) {
            return say("关着的那只还在名单上，可这里读不到它：先把它打掉，「傀儡」变 0 再输");
        }
        if (listed && !t8Settles(where) && it->pos.x > data::kT8CageX) { // only one that is in the east cage
            s.at = it->pos;
        } else {
            if (it != found.end()) {
                mW.remove(s.id);
                say(listed ? "笼子里那只清掉，换一只新的" : "笼子里那只不在名单上了，清掉换一只");
            }
            mTags.erase(s.id);
            s.id = 0;
        }
    }
    s.where = where;
    s.since = 0;
    s.offAt.reset();
    s.away = false;
    if (!s.id) {
        s.waiting = true;
        return say(std::format("T8 {}：等测试村刷下一只铁傀儡，刷出来先{}", t8Name(where), t8Settles(where) ? "放进村边的围栏" : "关进跑道东头的笼子"));
    }
    s.waiting = false;
    t8Begin();
}

bool Sites::t8Tp(Vec3 const& to) {
    auto& s  = *mT8;
    bool  ok = mW.run(std::format(
        "tp @e[type=iron_golem,c=1,x={:.2f},y={:.2f},z={:.2f},r=4] {} {} {}",
        s.at.x,
        s.at.y,
        s.at.z,
        to.x,
        to.y,
        to.z
    ));
    if (ok) s.at = to;
    return ok;
}

void Sites::t8Capture(std::int64_t id, Vec3 const& at) {
    auto& s   = *mT8;
    s.waiting = false;
    s.id      = id;
    s.at      = at;
    s.listed  = false;
    s.takenAt = now();
    s.listedAt.reset();
    mTags[id] = {"T8", now(), std::nullopt}; // not part of a test segment's deaths from here on
    auto const* to = t8Settles(s.where) ? data::kT8Near : data::kT8Hold;
    if (!t8Tp({to[0], to[1], to[2]})) {
        mTags.erase(id);
        s.id    = 0;
        s.where = 0;
        return say("没挪动那只铁傀儡，T8 停了");
    }
    say(t8Settles(s.where) ? "抓到一只，放进村边的围栏了，等它进名单" : "抓到一只，关进笼子了，等它进名单");
}

void Sites::t8Begin() {
    auto& s = *mT8;
    if (s.where == 'l') {
        if (!t8Tp({data::kT8Hold[0], data::kT8Hold[1], data::kT8Hold[2]})) {
            s.where = 0;
            return say("没挪动那只铁傀儡，T8 停了");
        }
        say("在村边待满 30 秒还在名单上，一步传到跑道东头的笼子（盒子外约 130 格）");
    } else if (s.where == 'd') {
        int const depth = data::kT8Drops[s.drop];
        int const x     = static_cast<int>(std::floor(data::kT8Near[0]));
        runQuiet(data::kT8DropClear);
        for (int y = P - 1; y > P - depth; --y) { // the shaft is open sky unless the terrain reaches it
            auto b = mW.block({x, y, TZ});
            if (!b.empty() && b != "minecraft:air") {
                s.where = 0;
                return say(std::format("下面 {} 格有方块挡着，掉不到 {} 格，T8 停了", P - y, depth));
            }
        }
        runQuiet(data::kT8DropCage[s.drop]);
        runQuiet(data::kT8PenOpen);
        s.at     = {data::kT8Near[0], static_cast<double>(P + 1 - depth), data::kT8Near[2]};
        s.landed = false;
        say(std::format(
            "在村边待满 30 秒还在名单上，撤掉脚下的地板，让它掉 {} 格（比中心床低 {} 格）",
            depth,
            data::kBedY - (P + 1 - depth)
        ));
    } else if (s.where == 'o') {
        auto const& g = data::kGo_t8_out;
        if (!mW.run(std::format("tp @s {} {} {} facing {} {} {}", g.at[0], g.at[1], g.at[2], g.look[0], g.look[1], g.look[2]))) {
            s.where = 0;
            return say("传送失败，T8 停了");
        }
        say("人送到测试村西边了：笼子离这里 14 个区块，在模拟距离 12 外面；平台看得见，别走开");
    } else {
        say("关在笼子里（盒子外约 130 格），人在 go_t8，都在模拟距离里");
    }
    s.since = now();
    s.offAt.reset();
    say("开始等 25 分钟（游戏时间），测试村刷出下一只就报第几秒；可以 /vv skip 25 20");
}

void Sites::t8Spawned(std::int64_t id) {
    auto& s = *mT8;
    if (id == s.id) return;
    bool listed = listedIn(mW.villageAround({TX, data::kBedY, TZ}), s.id);
    say(std::format("第 {} 秒测试村刷出下一只了，那时名单上{}关着的那只", (now() - s.since) / 20, listed ? "还有" : "已经没有"));
    t8End("spawned");
}

// One tests.jsonl line for a hold. result: "spawned" (the village's next golem came), "none" (25 minutes and none),
// "died" (the held golem died during the hold).
void Sites::t8End(char const* result) {
    auto& s      = *mT8;
    bool  listed = listedIn(mW.villageAround({TX, data::kBedY, TZ}), s.id);
    nlohmann::json j{{"kind", "t8"},          {"where", t8Key(s.where)}, {"result", result},       {"seconds", (now() - s.since) / 20},
                     {"listedAtEnd", listed}, {"away", s.away},          {"day", mW.today()},      {"at", mW.clock()}};
    if (s.offAt) j["offSec"] = (*s.offAt - s.since) / 20;
    if (s.where == 'd') {
        j["depth"]  = data::kT8Drops[s.drop];
        j["landed"] = s.landed;
    }
    mW.append("tests", j);
    char w  = s.where;
    s.where = 0;
    s.since = 0;
    std::string_view r = result;
    if (r == "died") return;
    if (r == "none") say(std::format("等满 25 分钟，测试村没刷下一只，名单上{}关着的那只", listed ? "还有" : "已经没有"));
    if (w == 'o') say("回看台：/ifd go_t8");
    if (w == 'd') {
        int const depth = data::kT8Drops[s.drop];
        int const below = data::kBedY - 12 - (P + 1 - depth); // under the village box (12 below the centre bed)
        if (!listed && s.drop + 1 < static_cast<int>(std::size(data::kT8Drops))) {
            ++s.drop;
            return say(std::format("掉 {} 格不占了。下一档 {} 格，再输 t8_drop", depth, data::kT8Drops[s.drop]));
        }
        s.drop = 0;
        return say(std::format(
            "掉 {} 格（村庄范围下面 {} 格）{}；t8_clear 拆跑道",
            depth,
            below,
            listed ? "还占名额" : "不占了"
        ));
    }
    say(w == 'f'   ? "下一处：t8_out"
        : w == 'o' ? "下一处：t8_late"
                   : "下一项：t8_drop（想再测一次就再输 t8_late）");
}

void Sites::t8Second() {
    if (!mT8 || !mT8->where || mT8->waiting) return;
    auto& s = *mT8;
    auto  v = mW.villageAround({TX, data::kBedY, TZ});
    if (!v) {
        s.where = 0;
        return say("读不到测试村的村庄了，T8 停了");
    }
    bool listed = listedIn(v, s.id);
    auto found  = mW.entities(GOLEM, s.at, 16);
    auto it     = std::find_if(found.begin(), found.end(), [&](auto const& e) { return e.id == s.id; });
    bool here   = it != found.end();
    // 'd' before landing: s.at stays on the landing spot, or a golem caught mid-fall would be searched for there.
    if (here && s.where == 'd' && s.since && !s.landed) {
        if (it->pos.y < s.at.y + 1) {
            s.landed = true;
            s.at     = it->pos;
            runQuiet(data::kT8PenFloor);
            say("落到底了");
        }
    } else if (here) {
        s.at = it->pos;
    }
    if (!s.since) { // taken: wait for it to show up on the list before the hold begins
        if (s.listedAt) { // 'l', 'd': standing by the village
            if (!listed) {
                mW.append("tests", {{"kind", "t8"}, {"where", t8Key(s.where)}, {"result", "dropped_near"},
                                    {"seconds", (now() - *s.listedAt) / 20}, {"day", mW.today()}, {"at", mW.clock()}});
                mW.remove(s.id);
                mTags.erase(s.id);
                s.id = 0;
                s.listedAt.reset();
                s.waiting = true;
                return say("这只在村边就掉出名单了，记一笔，清掉等下一只");
            }
            if (now() - *s.listedAt < T8_SETTLE) return;
            return t8Begin();
        }
        if (listed) {
            s.listed = true;
            if (t8Settles(s.where)) {
                s.listedAt = now();
                return say("进名单了，在村边再待 30 秒");
            }
            return t8Begin();
        }
        if (now() - s.takenAt < T8_JOIN) return;
        mW.remove(s.id);
        mTags.erase(s.id);
        s.id      = 0;
        s.waiting = true;
        return say("这只没进名单，清掉，等下一只");
    }
    if (auto p = mW.player(); p && !s.away) {
        auto const& g = s.where == 'o' ? data::kGo_t8_out : data::kGo_t8;
        if (std::hypot(p->x - g.at[0], p->y - g.at[1], p->z - g.at[2]) > T8_AWAY) {
            s.away = true;
            say("人离开看台了，这段照跑，结果里记一笔");
        }
    }
    if (!listed && !s.offAt) {
        s.offAt = now();
        say(std::format("第 {} 秒名单上没它了（「傀儡」该变 0），接着看刷不刷下一只", (now() - s.since) / 20));
    }
    if (now() - s.since >= T8_HOLD) t8End("none");
}

void Sites::onGolemDie(std::int64_t id, std::string const& cause) {
    auto it = mTags.find(id);
    if (it == mTags.end()) {
        // 12-05 second trial: two magma pits counted 4 deaths for 3 golems. A death reported again for an R1 golem already
        // counted is only noted, never counted twice.
        if (auto d = mR1Dead.find(id); d != mR1Dead.end()) ++mR1Again[d->second];
        return;
    }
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
        if (k >= 0 && k < kPits) {
            ++mR1Died[k];
            if (!g.dropped) ++mR1Extra[k];
            mR1Kt[k].push_back(took);
            mR1Dead[id] = k;
            mW.append("tests", {{"kind", "r1_death"}, {"pit", std::string(1, data::kR1Pits[k].key)}, {"golem", id}, {"seconds", took},
                                {"cause", cause}, {"dropped", g.dropped}, {"day", mW.today()}, {"at", mW.clock()}});
        }
        mR1LastDeath = t;
    } else if (g.where == "T") {
        if (mSeg && g.seg == mSeg->n) {
            ++mSeg->died;
            mSeg->killT.push_back(took);
        }
    } else if (g.where == "T8") {
        if (mT8 && mT8->id == id) {
            if (mT8->where && mT8->since) {
                say(std::format("关着的那只死了（{}），这段停了，重输一次", cause));
                t8End("died");
            } else if (mT8->where) {
                mT8->waiting = true;
                say("抓到的那只死了，等下一只");
            }
            mT8->id = 0;
        }
    } else if (g.where == "R7") {
        if (mR7.golem && mR7.golem->id == id && !mR7.golem->dead) r7Died(took, cause);
    } else if (g.where.starts_with("R3 ")) {
        (g.where.ends_with("3×3") ? mR3Res3 : mR3Res4).push_back(took);
        if (mR3Res3.size() + mR3Res4.size() >= 6) r3Report(false);
    }
}

void Sites::onCatSpawn(Vec3 const& l) {
    if (mC.on && !mC.tEnd && inMain(l)) ++mC.cats;
}

void Sites::onItemSpawn(Drop const& d) {
    auto const& l = d.pos;
    if (!inR1(l)) return;
    int   k    = nearestPit(l);
    auto& list = mR1Items[k];
    if (list.size() < 300) list.push_back(l.y);
    if (d.type == "minecraft:iron_ingot") mR1DropIron[k] += d.count;
    else if (d.type == "minecraft:poppy") mR1DropPoppy[k] += d.count;
}

void Sites::second() {
    clearMonsters();
    if (mC.on && mC.origin && !mC.tEnd && now() % 100 < 20) {
        auto s     = readBoxes();
        mC.nowIron  = s.iron;
        mC.nowPoppy = s.poppy;
    }
    autoTick();
    hAutoTick();
    wSecond();
    wAutoTick();
    if (mSeg && mSeg->real && !(mAuto && mAuto->away)) {
        int alive = static_cast<int>(std::count_if(mTags.begin(), mTags.end(), [](auto const& kv) { return kv.second.where == "T"; }));
        if (alive >= std::max(1, mSeg->cap)) mSeg->full += 20;
    }
    if ((mC.on && mC.origin && !mC.tEnd) || mSeg || mAuto || mHSeg || mHAuto) board(false);
    if (!mR3Reported && now() - mR3T0 > 90 * 20) r3Report(true);
    t8Second();
    t10Second();
    r1SlideSecond();
    if (mR7.golem && !mR7.golem->dead && !mR7.golem->raised) { // 12-05: held up on a piston head, as in the trial
        for (auto const& e : mW.entities(GOLEM, {data::kR7X + 1.0, static_cast<double>(data::kR7F), data::kR7Z + 1.0}, 4.0)) {
            if (e.id != mR7.golem->id || e.pos.y < data::kR7F + 0.9) continue;
            mR7.golem->raised = true;
            mW.append("tests", {{"kind", "r7_raised"}, {"y", e.pos.y}, {"seconds", ticksToSec(now() - mR7.golem->t0)}, {"day", mW.today()}, {"at", mW.clock()}});
            say(std::format("铁傀儡被托高了，脚在 y={:.2f}", e.pos.y));
        }
    }
    if (mR7.golem && !mR7.golem->dead && !mR7.golem->warned && now() - mR7.golem->t0 > R7_SLOW) {
        mR7.golem->warned = true;
        say("两分钟还没死，输 r7_check 看看");
    }
}

void Sites::onTick() {
    if (mR7.watch) r7Sample();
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
                                "t_wet", "t_lava", "t_fire", "t_blocks", "t_soul", "t_long"};
        for (int size : data::kSizes) s.insert(std::format("t_p{}", size));
        for (int dist : data::kT10Dists) s.insert(std::format("t10_{}", dist));
        return s;
    }();
    if (mAuto && autoBlock.contains(m)) return say("正在自动跑，先输 t_auto_stop");
    static std::set<std::string> const smallBlock{"h_v10", "h_work", "h_maps", "h_forget"}; // 12-05
    if (mHAuto && smallBlock.contains(m)) return say("小村正在自动跑，先输 h_auto_stop");

    // Site functions: only when the player stands by that site (its chunks are loaded).
    auto guarded = [&](char const* zone, auto&& body) {
        if (!inZone(src, zone)) return say(std::format("人不在场地旁边，先输 go_{}", zone));
        body();
    };

    if (m == "help") {
        // 12-05: R4 and T8 were missing; t_long, t_soul and T10 are new; the small village (T12, T13). Eight lines.
        say("计数：count_start / count_show / count_stop / count_rescan");
        say("对照：go_r1 r1_build r1_drop r1_check r1_clear / go_r2 r2_build r2_water r2_clear / go_r3 r3_build r3_drop r3_status r3_clear / go_r4 r4_build r5_rod r4_clear / back");
        say("三叉戟：go_r7 r7_build r7_fire r7_wet r7_dry r7_drop r7_check r7_kick r7_clear");
        say("测试村：go_t go_t_top / t_build / t_v30 t_v20 t_v10 / t_work / t_auto_a t_auto_b t_auto_c t_auto_stop t_long / t_show t_maps t_forget");
        say("测试村手动：t_start t_stop / t_real t_instant / t_wet t_p19 t_p17 t_p15 t_p13 t_p11 t_p9 t_p7 t_p5 / t_blocks / t_lava t_fire t_soul / t_clear");
        say("测试村东边：go_t8 t8_build t8_far t8_out t8_late t8_drop t8_stop t8_clear / go_t10 t10_88 t10_96 t10_100 t10_104 t10_read t10_clear");
        say("小村：go_h go_h_top / h_build / h_v10 / h_work / h_auto_a h_auto_b h_auto_stop / h_show h_maps h_read h_forget / h_clear");
        say("T14 村民散在村里干活：go_t14 go_t14_top / t14_build / t14_v10 / t14_work / t14_auto t14_auto_stop / t14_show t14_read t14_forget / t14_clear");
        say("天气：sun / weather_on　清怪：mobs（测试村、小村里的怪每秒清掉，默认开，再输一次关）");
    } else if (m == "sun") {
        mW.run("weather clear");
        mW.run("gamerule doweathercycle false");
        say("放晴了，不会再下雨，测完输 weather_on");
    } else if (m == "weather_on") {
        mW.run("gamerule doweathercycle true");
        say("天气变化恢复了");
    } else if (m == "mobs") {
        toggleMobs();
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
        if (!mC.origin) return say("还没开始计数，先输 count_start");
        auto before = readBoxes();
        scanBoxes();
        auto after = readBoxes();
        // What was already in newly found containers is not output: shift the base by the difference.
        mC.baseIron  += after.iron - before.iron;
        mC.basePoppy += after.poppy - before.poppy;
        mC.nowIron    = after.iron;
        mC.nowPoppy   = after.poppy;
        say(std::format("重扫完了，现在 {} 个箱子、木桶、漏斗", after.n));
    } else if (m.starts_with("go_")) {
        go(m.substr(3), src);
    } else if (m == "back") {
        back(src);
    } else if (m == "r1_build") {
        guarded("r1", [&] {
            r1Reset();
            runQuiet(data::kR1Build);
            mR1Built = true;
            for (auto& sw : mR1Slide) sw = {};
            after(10, [this] { r1SlideBuilt(); });
            say("R1 搭好了，输 r1_drop 往八个坑里丢铁傀儡");
            for (int i = 0; i < kPits; ++i) { // 12-05: nine carts under each of the two cart pits
                auto const& pit = data::kR1Pits[i];
                if (data::kR1CartPits.find(pit.key) == std::string_view::npos) continue;
                auto n = mW.carts({pit.x + 0.5, static_cast<double>(data::kR1RailY), data::kR1Z + 0.5}, 2.0).size();
                std::string_view label = PIT_LABEL[i];
                if (n != 9) say(std::format("{}坑下面的矿车有 {} 辆，应该是 9 辆", label.substr(0, label.find("（")), n));
            }
        });
    } else if (m == "r1_drop") {
        r1Drop(src);
    } else if (m == "r1_check") {
        r1Check();
    } else if (m == "r1_clear") {
        guarded("r1", [&] {
            runQuiet(data::kR1Clear);
            mR1Built = false;
            say("R1 拆掉了");
        });
    } else if (m == "r2_build") {
        guarded("r2", [&] {
            runQuiet(data::kR2Build);
            say("R2 搭好了，输 r2_water 放水");
        });
    } else if (m == "r2_water") {
        guarded("r2", [&] {
            runQuiet(data::kR2Water);
            say("水放好了，看西边水有没有长满、岩浆有没有变黑曜石");
        });
    } else if (m == "r2_clear") {
        guarded("r2", [&] {
            runQuiet(data::kR2Clear);
            say("R2 拆掉了");
        });
    } else if (m == "r3_build") {
        guarded("r3", [&] {
            runQuiet(data::kR3Build);
            say("R3 搭好了，西边 3×3，东边 4×4，等水流满再输 r3_drop");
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
            mR5 = R5{0, false, mR5.gen + 1}; // 12-05 second trial: r5_rod starts again from the farthest rod
            runQuiet(data::kR4Build);
            say("R4 搭好了，西边测僵尸，中间测闪电，东边测铁傀儡");
        });
    } else if (m == "r5_rod") {
        r5Rod(src);
    } else if (m == "r4_clear") {
        guarded("r4", [&] {
            mR5 = R5{0, false, mR5.gen + 1}; // a strike under way is dropped; the next r5_rod starts from the farthest
            runQuiet(data::kR4Clear);
            say("R4 拆掉了");
        });
    } else if (m == "t8_build") {
        guarded("t8", [&] {
            runQuiet(data::kT8Build);
            say("T8 跑道搭好了，东头是笼子；10 个村民上过班再输 t8_late");
        });
    } else if (m == "t8_clear") {
        guarded("t8", [&] {
            bool gone = false;
            if (mT8 && mT8->id) { // the caged golem would keep the village's one place after the runway is gone
                auto found = mW.entities(GOLEM, mT8->at, 16);
                if (std::any_of(found.begin(), found.end(), [&](auto const& e) { return e.id == mT8->id; })) {
                    mW.remove(mT8->id);
                    gone = true;
                }
                mTags.erase(mT8->id);
            }
            mT8.reset();
            runQuiet(data::kT8Clear);
            say(gone ? "T8 跑道拆掉了，关着的那只也清掉了" : "T8 跑道拆掉了");
        });
    } else if (m == "t8_far") {
        t8Hold('f', src);
    } else if (m == "t8_out") {
        t8Hold('o', src);
    } else if (m == "t8_late") {
        t8Hold('l', src);
    } else if (m == "t8_drop") {
        t8Hold('d', src);
    } else if (m == "t8_stop") {
        if (!mT8 || !mT8->where) return say("T8 没在等");
        mT8->where   = 0;
        mT8->waiting = false;
        mT8->since   = 0;
        say("T8 停了，关着的那只留着");
    } else if (m == "r7_build") {
        guarded("r7", [&] { r7Build(); });
    } else if (m == "r7_clear") {
        guarded("r7", [&] {
            mR7 = R7{mR7.gen + 1};
            std::erase_if(mTags, [](auto const& kv) { return kv.second.where == "R7"; });
            runQuiet(data::kR7Clear);
            say("R7 拆掉了");
        });
    } else if (m == "r7_kick") {
        guarded("r7", [&] {
            runQuiet(data::kR7ObsOff);
            runQuiet(data::kR7Obs[mR7.combo % 2]);
            say("侦测器重放了，看活塞动不动");
            r7Watch(false);
        });
    } else if (m == "r7_wet" || m == "r7_dry") {
        guarded("r7", [&] {
            bool on = m == "r7_wet";
            runQuiet(on ? std::span<std::string_view const>(data::kR7Wet) : std::span<std::string_view const>(data::kR7Dry));
            mR7.wet = on;
            say(on ? "井底放水了" : "井底的水放掉了");
            if (on) return;
            after(10, [this, gen = mR7.gen] {
                if (gen != mR7.gen) return;
                int left = 0;
                for (auto const& h : data::kR7Heads) {
                    auto b = mW.block({h.x, data::kR7F, h.z});
                    left += (b == "minecraft:water" || b == "minecraft:flowing_water") ? 1 : 0;
                }
                if (left) say(std::format("还有 {} 格水没放掉，再输 r7_dry", left));
            });
        });
    } else if (m == "r7_fire") {
        r7Fire(src);
    } else if (m == "r7_drop") {
        r7Drop(src);
    } else if (m == "r7_check") {
        r7Check(src);
    } else if (m == "t_build") {
        guarded("t", [&] {
            runQuiet(data::kTBuild);
            tReset();
            say("测试村搭好了，接着输 t_v30 放村民");
        });
    } else if (m == "t_clear") {
        guarded("t", [&] {
            tReset();
            runQuiet(data::kTClear);
            say("测试村拆掉了");
        });
    } else if (m == "t_wet") {
        guarded("t", [&] {
            blocksGone();
            runQuiet(data::kWet);
            mPlat = 9;
            mWet  = true;
            say("平台铺回 19×19 带水了");
        });
    } else if (m.starts_with("t_p")) {
        int size = std::atoi(m.c_str() + 3);
        guarded("t", [&] {
            blocksGone();
            int i = sizeIndex(size);
            runQuiet(data::kPlat[i]);
            mPlat           = data::kRadius[i];
            mWet            = false;
            std::string what = data::kRadius[i] == 9 ? std::string("平台铺满 19×19，水清掉了")
                                                     : std::format("平台只留中间 {}×{}，水清掉了", size, size);
            say(what + "，测之前先输 t_instant");
        });
    } else if (m == "t_blocks") {
        guarded("t", [&] { tBlocks(); });
    } else if (m == "t_fire") {
        guarded("t", [&] {
            runQuiet(data::kKillFire);
            mKill = "fire";
            say("洞底换成营火了");
        });
    } else if (m == "t_soul") {
        guarded("t", [&] {
            runQuiet(data::kKillSoul);
            mKill = "soul";
            say("洞底换成灵魂营火了");
        });
    } else if (m == "t_long") {
        toggleLong();
    } else if (m == "t10_read") {
        if (!inZone(src, "t10")) return say("人不在场地旁边，先输 go_t10");
        t10Report("read");
    } else if (m == "t10_clear") {
        t10Clear(src);
    } else if (m.starts_with("t10_")) {
        t10Place(std::atoi(m.c_str() + 4), src);
    } else if (m == "t_lava") {
        guarded("t", [&] {
            runQuiet(data::kKillLava);
            mKill = "lava";
            say("洞底换回岩浆了");
        });
    } else if (m == "t_v10" || m == "t_v20" || m == "t_v30") {
        // 12-05: T8 reads the test village's golem list; changing its villagers mid-run changes the village under test.
        if (mT8 && mT8->where) return say("T8 在等，换村民会改掉正在测的村子，先输 t8_stop");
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
    } else if (m == "h_build") {
        guarded("h", [&] {
            runQuiet(data::kHBuild);
            hReset();
            say("小村搭好了，接着输 h_v10 放村民");
        });
    } else if (m == "h_clear") {
        guarded("h", [&] {
            hReset();
            runQuiet(data::kHClear);
            say("小村拆掉了");
        });
    } else if (m == "h_v10") {
        auto const& v = smallLayout();
        fillVillagers(v, mHFill, static_cast<int>(v.pods.size()), src, [this] {
            after(200, [this, gen = mHFill.gen] { // 10 seconds after the last one: read the village once
                if (gen == mHFill.gen) hRead();
            });
        });
    } else if (m == "h_work") {
        tWork();
    } else if (m == "h_read") {
        if (!near(where(src), "h")) return say("人不在小村旁边，先输 go_h");
        hRead();
    } else if (m == "h_auto_a" || m == "h_auto_b") {
        hAutoStart(m.back(), src);
    } else if (m == "h_auto_stop") {
        hAutoStop();
    } else if (m == "h_show") {
        hShow();
    } else if (m == "h_maps") {
        hMaps(src);
    } else if (m == "h_forget") {
        mHResults.clear();
        mHLoaded    = true;
        mHFloorTold = false;
        mW.save("hamlet", nlohmann::json::array());
        say("小村存的结果清空了");
    } else if (m == "t14_build") {
        guarded("t14", [&] {
            runQuiet(data::kWBuild);
            wReset();
            say("T14 场地搭好了，接着输 t14_v10 放村民");
        });
    } else if (m == "t14_clear") {
        guarded("t14", [&] {
            wReset();
            runQuiet(data::kWClear);
            say("T14 场地拆掉了");
        });
    } else if (m == "t14_v10") {
        wFill(src);
    } else if (m == "t14_work") {
        tWork();
    } else if (m == "t14_read") {
        if (!near(where(src), "t14")) return say("人不在 T14 场地旁边，先输 go_t14");
        wSample(true);
    } else if (m == "t14_auto") {
        wAutoStart(src);
    } else if (m == "t14_auto_stop") {
        if (!mWAuto) return say("T14 没在自动跑");
        if (mWSeg) wEnd("中途停了");
        mWAuto.reset();
        say("T14 自动跑停了");
    } else if (m == "t14_show") {
        wShow();
    } else if (m == "t14_forget") {
        mWResults.clear();
        mWLoaded = true;
        mW.save("t14", nlohmann::json::array());
        say("T14 存的结果清空了");
    } else if (m == "t_forget") {
        mResults.clear();
        mLoaded     = true;
        mBlocksTold = false;
        saveResults();
        say("测试村存的结果清空了");
    } else {
        say("不认识的指令：" + m);
    }
}

} // namespace vv::ifd
