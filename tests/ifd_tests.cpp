// The iron farm test sites (src/sites/IfdLogic) in a fake world: a port of the workbench pack's smoke test (tools/smoke.mjs, 1.3.2)
// plus checks on the site data. The fake world knows only block names, entities and the few vanilla commands the sites run.
// Iron golems spawn on the platform layer with a 1/700 chance per tick (the rate the iron farm episode measured, #26),
// one per 10 villagers (#27), and die 15 s (lava), 25 s (soul campfire) or 50 s (campfire) later; setblock/fill that change
// nothing fail.
// None of this is the game's rule: the run shows that the flow goes through without errors. In-game results come from in-game tests.

#include "check.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <tuple>

#include "core/VillageChanges.h"
#include "core/VillageFormula.h"
#include "sites/IfdData.h"
#include "sites/IfdLogic.h"

namespace {

namespace d = vv::ifd::data;
using vv::BlockPos;
using vv::Vec3;
using vv::ifd::Sites;

constexpr int TX = d::kTX, TZ = d::kTZ, P = d::kP;

constexpr char const* GOLEM    = "minecraft:iron_golem";
constexpr char const* VILLAGER = "minecraft:villager_v2";

std::vector<std::string> words(std::string const& s) {
    std::istringstream       in(s);
    std::vector<std::string> out;
    for (std::string w; in >> w;) out.push_back(w);
    return out;
}

struct Ent {
    std::string type;
    Vec3        pos;
};

class FakeWorld : public vv::ifd::World {
public:
    std::uint64_t                                                       t    = 0;
    int                                                                 tod  = 1000;
    std::uint32_t                                                       seed = 12345;
    std::vector<std::string>                                            log;
    std::vector<std::string>                                            unknown;
    std::vector<std::string>                                            ran; // every command, in order
    std::map<std::tuple<int, int, int>, std::string>                    blocks;
    std::map<std::tuple<int, int, int>, std::string>                    states; // the "[...]" written with setblock / fill
    std::map<std::tuple<int, int, int>, vv::ifd::ContainerInfo>         boxes;  // contents of dispensers, chests, hoppers
    std::function<void()>                                               onSim;  // a test's own fake rule, run every tick
    std::map<std::int64_t, Ent>                                         ents;
    std::int64_t                                                        nextId = 1;
    Vec3                                                                pl{0, 70, 0};
    std::map<std::string, nlohmann::json>                               store;
    std::map<std::string, std::vector<nlohmann::json>>                  streams;
    std::map<std::string, int>                                          board;
    std::multimap<std::uint64_t, std::pair<std::int64_t, std::string>> deaths;
    std::vector<std::pair<std::int64_t, Vec3>>                          spawnEvents; // delivered next tick, like the mod's queue
    std::vector<std::pair<std::int64_t, std::string>>                   dieEvents;
    Sites*                                                              sites = nullptr;
    std::set<std::int64_t>                                              listed; // the village's golem list
    vv::RealBox villageBox{
        {TX - 32.0, 270.0, TZ - 32.0},
        {TX + 32.0, 294.0, TZ + 32.0}
    };
    double fakeLeave = 20; // fake rule: a golem leaves the list this far outside the box

    // mulberry32, as in smoke.mjs
    double rand() {
        seed += 0x6D2B79F5u;
        std::uint32_t x = seed;
        x               = (x ^ (x >> 15)) * (1u | x);
        x               = (x + ((x ^ (x >> 7)) * (61u | x))) ^ x;
        return static_cast<double>(x ^ (x >> 14)) / 4294967296.0;
    }

    std::string getB(int x, int y, int z) const {
        auto it = blocks.find({x, y, z});
        return it == blocks.end() ? std::string("minecraft:air") : it->second;
    }
    bool setB(int x, int y, int z, std::string const& type) {
        auto old = getB(x, y, z);
        if (type == "minecraft:air") {
            blocks.erase({x, y, z});
        } else {
            blocks[{x, y, z}] = type;
        }
        return old != type;
    }
    bool setS(int x, int y, int z, std::string const& type, std::string const& st) {
        bool changed = setB(x, y, z, type);
        auto key     = std::make_tuple(x, y, z);
        auto old     = states.contains(key) ? states[key] : std::string();
        if (type == "minecraft:air" || st.empty()) {
            states.erase(key);
        } else {
            states[key] = st;
        }
        return changed || old != st;
    }
    int count(char const* type) const {
        return static_cast<int>(std::count_if(ents.begin(), ents.end(), [&](auto const& kv) { return kv.second.type == type; }));
    }
    int countBlocks(char const* type) const {
        return static_cast<int>(std::count_if(blocks.begin(), blocks.end(), [&](auto const& kv) { return kv.second == type; }));
    }

    std::int64_t spawn(std::string const& type, Vec3 p) {
        auto id = nextId++;
        ents[id] = {type, p};
        if (type == GOLEM) spawnEvents.emplace_back(id, p);
        if (type == GOLEM && inVillage(p)) listed.insert(id);
        return id;
    }
    void kill(std::int64_t id, std::string const& cause) {
        auto it = ents.find(id);
        if (it == ents.end()) return;
        bool golem = it->second.type == GOLEM;
        ents.erase(it);
        listed.erase(id);
        if (golem) dieEvents.emplace_back(id, cause);
    }

    // ---------- World ----------
    [[nodiscard]] std::uint64_t tick() const override { return t; }
    void                        say(std::string const& text) override { log.push_back(text); }
    [[nodiscard]] std::optional<Vec3> player() const override { return pl; }
    [[nodiscard]] int                 timeOfDay() const override { return ((tod % 24000) + 24000) % 24000; }
    [[nodiscard]] std::string         block(BlockPos const& p) const override { return getB(p.x, p.y, p.z); }
    [[nodiscard]] std::vector<BlockPos> containers(vv::BlockBox const&) const override { return {}; }
    bool cartsInBlocks = false; // a test's own rule: a block with no container of its own reads a cart near it (12-05)
    [[nodiscard]] std::optional<vv::ifd::ContainerInfo> container(BlockPos const& p) const override {
        auto b = getB(p.x, p.y, p.z);
        if (b != "minecraft:dispenser" && b != "minecraft:chest" && b != "minecraft:hopper") {
            if (!cartsInBlocks) return std::nullopt;
            for (auto const& c : carts({p.x + 0.5, p.y + 0.5, p.z + 0.5}, 1.5)) return c.box;
            return std::nullopt;
        }
        auto it = boxes.find({p.x, p.y, p.z});
        return it == boxes.end() ? vv::ifd::ContainerInfo{} : it->second;
    }
    std::map<std::int64_t, vv::ifd::ContainerInfo> cartBoxes; // what each minecart with hopper holds (12-05)
    [[nodiscard]] std::vector<vv::ifd::CartInfo> carts(Vec3 const& c, double r) const override {
        std::vector<vv::ifd::CartInfo> out;
        for (auto const& [id, e] : ents) {
            if (e.type != "minecraft:hopper_minecart" || std::hypot(e.pos.x - c.x, e.pos.y - c.y, e.pos.z - c.z) > r) continue;
            auto it = cartBoxes.find(id);
            out.push_back({e.pos, it == cartBoxes.end() ? vv::ifd::ContainerInfo{} : it->second});
        }
        return out;
    }
    std::map<std::int64_t, std::pair<std::string, int>> stacks; // item entities: what and how many (12-05 second trial)
    [[nodiscard]] std::vector<vv::ifd::Drop> drops(Vec3 const& c, double r) const override {
        std::vector<vv::ifd::Drop> out;
        for (auto const& [id, e] : ents) {
            if (e.type != "minecraft:item" || std::hypot(e.pos.x - c.x, e.pos.y - c.y, e.pos.z - c.z) > r) continue;
            auto it = stacks.find(id);
            out.push_back({id, e.pos, it == stacks.end() ? std::string() : it->second.first, it == stacks.end() ? 0 : it->second.second});
        }
        return out;
    }
    // A test's own drop: an item entity appears and the sites hear of it, as the mod's item poll would tell them.
    std::int64_t drop(Vec3 p, std::string const& type, int n) {
        auto id   = nextId++;
        ents[id]  = {"minecraft:item", p};
        stacks[id] = {type, n};
        sites->onItemSpawn({id, p, type, n});
        return id;
    }
    std::function<bool(Vec3 const&)> unreadable; // a test's own rule: entities here are not found (out of the loaded chunks)
    [[nodiscard]] std::vector<vv::ifd::EntityRef> entities(std::string_view type, Vec3 const& c, double r) const override {
        std::vector<vv::ifd::EntityRef> out;
        for (auto const& [id, e] : ents) {
            if (e.type != type) continue;
            if (unreadable && unreadable(e.pos)) continue;
            if (std::hypot(e.pos.x - c.x, e.pos.y - c.y, e.pos.z - c.z) <= r) out.push_back({id, e.pos});
        }
        return out;
    }
    void remove(std::int64_t id) override {
        ents.erase(id);
        listed.erase(id);
    }
    // 12-06: the fake's monster family is a short list of overworld hostiles.
    [[nodiscard]] std::vector<vv::ifd::EntityRef> monsters(BlockPos const& lo, BlockPos const& hi) const {
        static std::set<std::string> const fam{"minecraft:zombie", "minecraft:skeleton", "minecraft:creeper", "minecraft:spider",
                                               "minecraft:witch",  "minecraft:enderman", "minecraft:husk"};
        std::vector<vv::ifd::EntityRef> out;
        for (auto const& [id, e] : ents) {
            if (!fam.contains(e.type)) continue;
            if (e.pos.x < lo.x || e.pos.x >= hi.x + 1 || e.pos.y < lo.y || e.pos.y >= hi.y + 1 || e.pos.z < lo.z || e.pos.z >= hi.z + 1) continue;
            out.push_back({id, e.pos, e.type});
        }
        return out;
    }
    [[nodiscard]] std::vector<vv::ifd::EntityRef> monsters(vv::BlockBox const& b) const override { return monsters(b.min, b.max); }
    [[nodiscard]] std::optional<vv::ifd::VillageGolems> villageAround(BlockPos const& p) const override {
        auto const& b = villageBox;
        if (count(VILLAGER) == 0 || p.x < b.min.x || p.x > b.max.x || p.y < b.min.y || p.y > b.max.y || p.z < b.min.z || p.z > b.max.z)
            return std::nullopt;
        return vv::ifd::VillageGolems{b, {listed.begin(), listed.end()}};
    }
    [[nodiscard]] vv::ifd::CenterBed centerBed(BlockPos const& head) const override {
        if (getB(head.x, head.y, head.z) != "minecraft:bed" || count(VILLAGER) == 0) return {};
        return {true, head};
    }
    std::function<std::vector<vv::VillageSnapshot>()> villagesRule; // a test's own fake village table (T10)
    [[nodiscard]] std::vector<vv::VillageSnapshot> villages() const override { return villagesRule ? villagesRule() : std::vector<vv::VillageSnapshot>{}; }
    [[nodiscard]] std::optional<nlohmann::json> load(std::string_view name) const override {
        auto it = store.find(std::string(name));
        return it == store.end() ? std::nullopt : std::optional<nlohmann::json>(it->second);
    }
    void save(std::string_view name, nlohmann::json const& v) override { store[std::string(name)] = v; }
    void append(std::string_view s, nlohmann::json const& v) override { streams[std::string(s)].push_back(v); }
    [[nodiscard]] std::string clock() const override { return "12:00"; }
    [[nodiscard]] std::string today() const override { return "2026-12-02"; }

    static std::map<std::string, std::string> selector(std::string const& c) {
        std::map<std::string, std::string> kv;
        auto                               open = c.find('['), close = c.find(']');
        if (open != std::string::npos && close != std::string::npos) {
            std::stringstream in(c.substr(open + 1, close - open - 1));
            for (std::string part; std::getline(in, part, ',');) {
                if (auto eq = part.find('='); eq != std::string::npos) kv[part.substr(0, eq)] = part.substr(eq + 1);
            }
        }
        return kv;
    }

    bool run(std::string const& c) override {
        ran.push_back(c);
        auto a = words(c);
        if (a.empty()) return false;
        auto num  = [&](std::size_t i) { return std::stod(a.at(i)); };
        auto inum = [&](std::size_t i) { return static_cast<int>(std::lround(std::stod(a.at(i)))); };
        auto name = [&](std::size_t i) {
            auto w = a.at(i);
            if (auto cut = w.find('['); cut != std::string::npos) w = w.substr(0, cut);
            return "minecraft:" + w;
        };
        auto state = [&](std::size_t i) { return a.size() > i && a[i].starts_with("[") ? a[i] : std::string(); };
        if (a[0] == "setblock") return setS(inum(1), inum(2), inum(3), name(4), state(5));
        // testforblock x y z name [states]: the block is there with exactly those states (12-05, R7 reads the pistons back)
        if (a[0] == "testforblock") {
            auto key = std::make_tuple(inum(1), inum(2), inum(3));
            auto st  = state(5);
            if (getB(inum(1), inum(2), inum(3)) != name(4)) return false;
            return st.empty() || (states.contains(key) && states.at(key) == st);
        }
        if (a[0] == "fill") {
            int  x1 = inum(1), y1 = inum(2), z1 = inum(3), x2 = inum(4), y2 = inum(5), z2 = inum(6);
            auto type = name(7);
            auto st   = state(8);
            auto i    = st.empty() ? 8u : 9u;
            auto only = a.size() > i + 1 && a[i] == "replace" ? name(i + 1) : std::string();
            int  n    = 0;
            for (int x = std::min(x1, x2); x <= std::max(x1, x2); ++x)
                for (int y = std::min(y1, y2); y <= std::max(y1, y2); ++y)
                    for (int z = std::min(z1, z2); z <= std::max(z1, z2); ++z) {
                        if (!only.empty() && getB(x, y, z) != only) continue;
                        n += setS(x, y, z, type, st) ? 1 : 0;
                    }
            return n > 0;
        }
        // replaceitem block x y z slot.container 0 keep <item> <n>: only an empty container takes it
        if (a[0] == "replaceitem" && a.size() >= 10 && a[1] == "block" && a[5] == "slot.container" && a[7] == "keep") {
            auto key = std::make_tuple(inum(2), inum(3), inum(4));
            if (getB(inum(2), inum(3), inum(4)) != "minecraft:dispenser" || !boxes[key].sig.empty()) return false;
            boxes[key].sig = "0:" + name(8) + ":" + a[9] + ";";
            return true;
        }
        if (a[0] == "summon") {
            auto type  = a.at(1) == "villager" ? std::string(VILLAGER) : "minecraft:" + a.at(1);
            auto coord = [&](std::size_t i, bool centre) { return centre && a.at(i).find('.') == std::string::npos ? num(i) + 0.5 : num(i); };
            spawn(type, {coord(2, true), coord(3, false), coord(4, true)});
            return true;
        }
        if (a[0] == "kill") {
            auto kv = selector(c);
            auto g    = [&](char const* k) { return kv.contains(k) ? std::stod(kv[k]) : 0.0; };
            auto type = kv.contains("type") ? "minecraft:" + kv["type"] : std::string();
            std::vector<std::int64_t> hit;
            for (auto const& [id, e] : ents) {
                auto const& l = e.pos;
                if (!type.empty() && e.type != type) continue;
                if (l.x >= g("x") && l.x < g("x") + g("dx") + 1 && l.y >= g("y") && l.y < g("y") + g("dy") + 1 && l.z >= g("z")
                    && l.z < g("z") + g("dz") + 1)
                    hit.push_back(id);
            }
            for (auto id : hit) kill(id, "override");
            return !hit.empty();
        }
        if (a[0] == "time" && a.size() > 2 && a[1] == "add") {
            tod += std::stoi(a[2]);
            return true;
        }
        if (a[0] == "weather" || a[0] == "gamerule" || a[0] == "give") return true;
        if (a[0] == "tp" && a.size() >= 5 && a[1] == "@s") {
            pl = {num(2), num(3), num(4)};
            return true;
        }
        if (a[0] == "tp" && a.size() >= 5 && a[1].starts_with("@e[") && selector(c).contains("dx")) { // 12-09: every one in the box
            auto kv   = selector(c);
            auto type = "minecraft:" + kv["type"];
            auto g    = [&](char const* k) { return std::stod(kv[k]); };
            int  n    = 0;
            for (auto& [id, e] : ents) {
                auto const& l = e.pos;
                if (e.type != type || l.x < g("x") || l.x >= g("x") + g("dx") + 1 || l.y < g("y") || l.y >= g("y") + g("dy") + 1
                    || l.z < g("z") || l.z >= g("z") + g("dz") + 1)
                    continue;
                e.pos = {num(2), num(3), num(4)};
                ++n;
            }
            return n > 0;
        }
        if (a[0] == "tp" && a.size() >= 5 && a[1].starts_with("@e[")) {
            auto kv   = selector(c);
            auto type = "minecraft:" + kv["type"];
            Vec3 c0{std::stod(kv["x"]), std::stod(kv["y"]), std::stod(kv["z"])};
            double r = std::stod(kv["r"]);
            Ent*   best = nullptr;
            double bestD = r;
            for (auto& [id, e] : ents) {
                double dd = std::hypot(e.pos.x - c0.x, e.pos.y - c0.y, e.pos.z - c0.z);
                if (e.type == type && dd <= bestD) {
                    best  = &e;
                    bestD = dd;
                }
            }
            if (!best) return false;
            best->pos = {num(2), num(3), num(4)};
            return true;
        }
        if (a[0] == "scoreboard" && a.size() >= 3) {
            if (a[1] == "objectives") {
                if (a[2] == "remove") board.clear();
                return true;
            }
            auto q1 = c.find('"'), q2 = c.find('"', q1 + 1);
            if (a[1] == "players" && q1 != std::string::npos && q2 != std::string::npos) {
                auto who = c.substr(q1 + 1, q2 - q1 - 1);
                if (a[2] == "set") {
                    board[who] = std::stoi(words(c.substr(q2 + 1)).at(1));
                    return true;
                }
                if (a[2] == "reset") return board.erase(who) > 0;
            }
        }
        unknown.push_back(c);
        return false;
    }

    // ---------- the fake game's iron golems (see the top of this file) ----------
    static bool inVillage(Vec3 const& l) {
        return l.x >= TX - 18 && l.x < TX + 19 && l.z >= TZ - 15 && l.z < TZ + 16 && l.y >= 276 && l.y < 298;
    }
    void simTick() {
        if (rand() >= 1.0 / 700) return;
        int vill = 0, alive = 0, beds = 0;
        for (auto const& [id, e] : ents) {
            if (!inVillage(e.pos)) continue;
            if (e.type == VILLAGER) ++vill;
            if (e.type == GOLEM) ++alive;
        }
        for (auto const& [k, v] : blocks) beds += (v == "minecraft:bed" && std::get<1>(k) == 282) ? 1 : 0;
        if (vill < 10 || beds < 20) return;
        if (std::abs(pl.z - TZ) > 60 || pl.y < 250) return; // nothing spawns with the player away
        if (static_cast<int>(listed.size()) >= vill / 10) return; // 12-06: the village's golem list, as in the game
        int  dx    = static_cast<int>(std::floor(rand() * 17)) - 8;
        int  dz    = static_cast<int>(std::floor(rand() * 17)) - 8;
        auto under = getB(TX + dx, P, TZ + dz);
        if (under != "minecraft:stone_bricks" && under != "minecraft:gold_block") return;
        auto id   = spawn(GOLEM, {TX + dx + 0.5, P + 1.0, TZ + dz + 0.5});
        auto pit  = getB(TX, P - 2, TZ);
        bool fire = pit == "minecraft:campfire", soul = pit == "minecraft:soul_campfire";
        deaths.emplace(t + (fire ? 1000 : soul ? 500 : 300), std::make_pair(id, std::string(fire || soul ? "fire" : "lava")));
    }
    void flush() {
        auto sp = std::move(spawnEvents);
        spawnEvents.clear();
        for (auto const& [id, p] : sp) sites->onGolemSpawn(id, p);
        auto de = std::move(dieEvents);
        dieEvents.clear();
        for (auto const& [id, cause] : de) sites->onGolemDie(id, cause);
    }
    bool advance(long n, std::function<bool()> const& stop = {}) {
        for (long i = 0; i < n; ++i) {
            ++t;
            while (!deaths.empty() && deaths.begin()->first <= t) {
                auto [id, cause] = deaths.begin()->second;
                deaths.erase(deaths.begin());
                if (auto it = ents.find(id); it != ents.end() && inVillage(it->second.pos)) kill(id, cause);
            }
            std::erase_if(listed, [&](std::int64_t id) {
                auto it = ents.find(id);
                return it == ents.end() || vv::boxDistance(villageBox, it->second.pos) > fakeLeave;
            });
            flush();
            if (onSim) onSim();
            sites->onTick();
            simTick();
            if (stop && i % 20 == 0 && stop()) return true;
        }
        return false;
    }

    bool seen(std::string_view text, std::size_t from = 0) const {
        return std::any_of(log.begin() + static_cast<std::ptrdiff_t>(from), log.end(), [&](auto const& x) {
            return x.find(text) != std::string::npos;
        });
    }
    std::vector<std::string> startingWith(std::vector<std::string_view> const& heads, std::size_t from) const {
        std::vector<std::string> out;
        for (auto i = from; i < log.size(); ++i) {
            for (auto h : heads) {
                if (log[i].starts_with(h)) {
                    out.push_back(log[i]);
                    break;
                }
            }
        }
        return out;
    }
};

bool has(std::string const& s, std::string_view part) { return s.find(part) != std::string::npos; }

void dump(std::vector<std::string> const& lines) {
    if (!std::getenv("VV_VERBOSE")) return;
    for (auto const& l : lines) std::printf("    %s\n", l.c_str());
}

} // namespace

TEST_CASE("ifd data: 30 villager pods, 30 beds over 60 cells, centre bed head on the centre") {
    CHECK_EQ(std::size(d::kPods), 30u);
    CHECK_EQ(std::size(d::kBeds), 30u);
    CHECK(d::kBeds[0].x == TX && d::kBeds[0].z == TZ);
    CHECK(has(std::string(d::kBedBlock), "\"direction\"=0"));
    CHECK(has(std::string(d::kBedBlock), "\"head_piece_bit\"=true"));
    std::set<std::pair<int, int>> cells;
    for (auto const& b : d::kBeds) {
        cells.insert({b.x, b.z});     // head
        cells.insert({b.x, b.z - 1}); // foot (direction 0)
    }
    CHECK_EQ(cells.size(), 60u);
    // T7 takes away both halves of the centre bed.
    CHECK(d::kCenterOff[0] == "setblock 3000 282 -160 air");
    CHECK(d::kCenterOff[1] == "setblock 3000 282 -161 air");
}

TEST_CASE("ifd data: each platform size leaves the expected spawn cells") {
    FakeWorld w;
    for (auto c : d::kTBuild) w.run(std::string(c));
    auto bricks = [&](int r) {
        int n = 0;
        for (int dx = -r; dx <= r; ++dx)
            for (int dz = -r; dz <= r; ++dz) n += w.getB(TX + dx, P, TZ + dz) == "minecraft:stone_bricks" ? 1 : 0;
        return n;
    };
    // Inside the 17x17 the golems can spawn on, minus the 3x3 hole in the middle.
    int const expect[] = {280, 280, 216, 160, 112, 72, 40, 16};
    for (std::size_t i = 0; i < std::size(d::kSizes); ++i) {
        for (auto c : d::kPlat[i]) w.run(std::string(c));
        if (bricks(8) != expect[i]) std::printf("    %d x %d: %d cells\n", d::kSizes[i], d::kSizes[i], bricks(8));
        CHECK_EQ(bricks(8), expect[i]);
    }
    for (auto c : d::kPlat[0]) w.run(std::string(c));
    CHECK_EQ(bricks(9), 352);
    for (auto c : d::kWet) w.run(std::string(c));
    CHECK_EQ(bricks(9), 352);
    CHECK_EQ(w.getB(TX - 9, P + 1, TZ), "minecraft:water");
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd sites: the whole test village flow in the fake world (smoke.mjs)") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };

    cmd("help");
    CHECK(w.seen("测试村手动"));
    cmd("t_build"); // not by the site: only a hint
    CHECK(w.seen("人不在场地旁边"));
    cmd("go_t");
    CHECK(std::abs(w.pl.z - -184.5) < 0.01);
    cmd("t_build");
    CHECK_EQ(w.getB(TX, 282, TZ), "minecraft:bed");
    CHECK_EQ(w.getB(TX - 9, P + 1, TZ), "minecraft:water");
    cmd("t_v30");
    w.advance(20 * 200, [&] { return w.seen("30 个村民放完了"); });
    CHECK(w.seen("30 个村民放完了"));
    CHECK(w.seen("中心床认上了，中心在床头 (3000, 282, -160)"));
    CHECK_EQ(w.count(VILLAGER), 30);
    CHECK_EQ(w.countBlocks("minecraft:bed"), 30);
    cmd("t_work");
    w.advance(20 * 60 * 30, [&] { return w.seen("刷出第一只了"); });
    CHECK(w.seen("刷出第一只了"));

    // Auto run a; the player leaves the stand for 2 minutes in segment 2.
    auto k0 = w.log.size();
    cmd("t_auto_a");
    CHECK(w.seen("自动跑开始：T4、T6，村民 30→20→10，岩浆、营火、灵魂营火，一共 7 段，每段 25 只或 20 分钟", k0));
    CHECK(w.board.contains("自动·共几段") && w.board["自动·共几段"] == 7);
    w.advance(20 * 60 * 60, [&] { return w.seen("第 2/7 段开始", k0); });
    w.advance(20 * 60 * 3);
    w.pl = {3000.5, 300, -100};
    w.advance(20 * 120);
    cmd("go_t");
    bool doneA  = w.advance(20L * 60 * 60 * 4, [&] { return w.seen("自动跑完了", k0); });
    auto linesA = w.startingWith({"T4 ", "T6 "}, k0);
    CHECK(doneA);
    CHECK_EQ(linesA.size(), 7u);
    CHECK(w.seen("人离开看台了", k0) && w.seen("回到看台了", k0));
    CHECK(std::any_of(linesA.begin(), linesA.end(), [](auto const& l) { return has(l, "暂停了 "); }));
    // Segments 3 and 7 burn on a soul campfire; the chat line tells them from the campfire ones.
    CHECK(linesA.size() == 7u && linesA[2].starts_with("T6 30 个村民，灵魂营火：") && linesA[1].starts_with("T6 30 个村民："));
    CHECK(linesA.size() == 7u && linesA[6].starts_with("T6 10 个村民，灵魂营火："));
    CHECK(w.seen("第 3/7 段开始：T6 30 个村民，灵魂营火", k0));
    CHECK_EQ(w.count(VILLAGER), 10);
    CHECK_EQ(w.getB(TX, P - 2, TZ), "minecraft:soul_campfire");
    CHECK(has(w.states[{TX, P - 2, TZ}], "\"extinguished\"=false"));
    CHECK(!w.board.contains("自动·共几段"));

    // Auto run b, from above.
    cmd("go_t_top");
    k0          = w.log.size();
    cmd("t_auto_b");
    bool doneB  = w.advance(20L * 60 * 60 * 4, [&] { return w.seen("自动跑完了", k0); });
    auto linesB = w.startingWith({"T5 "}, k0);
    CHECK(doneB);
    CHECK_EQ(linesB.size(), 9u);
    CHECK(w.getB(TX - 9, P + 1, TZ) == "minecraft:water" && w.getB(TX, P - 1, TZ) == "minecraft:lava");
    CHECK(std::any_of(linesB.begin(), linesB.end(), [](auto const& l) { return l.starts_with("T5 5×5 不带水："); }));
    for (auto const& j : w.store["results"]) { // the chat line is short now: the rings are read from the saved results
        auto r = vv::ifd::resultFromJson(j);
        if (r.size != 5) continue;
        for (auto const& [ring, n] : r.rings) CHECK(ring < 6 || ring > 8);
    }

    // Results and gold maps.
    k0 = w.log.size();
    cmd("t_show");
    CHECK(w.seen("测试村结果一共 16 段", k0));
    CHECK(w.seen("自动跑现在每段 25 只或 20 分钟", k0));
    k0          = w.log.size();
    int maxGold = 0;
    cmd("t_maps");
    w.advance(20 * 200, [&] {
        maxGold = std::max(maxGold, w.countBlocks("minecraft:gold_block"));
        return w.seen("金块图放完了", k0);
    });
    CHECK(w.seen("金块图放完了", k0));
    CHECK(maxGold >= 5);
    CHECK_EQ(w.countBlocks("minecraft:gold_block"), 0);
    CHECK(w.store.contains("results") && w.store["results"].size() == 16u);
    CHECK_EQ(w.streams["tests"].size(), 16u);
    CHECK(w.streams["tests"].back().value("day", "") == "2026-12-02");

    // Manual: campfire, lava, platform.
    cmd("t_fire");
    CHECK(w.getB(TX, P - 2, TZ) == "minecraft:campfire" && w.getB(TX, P - 1, TZ) == "minecraft:air");
    cmd("t_lava");
    CHECK(w.getB(TX, P - 2, TZ) == "minecraft:polished_andesite_slab" && w.getB(TX, P - 1, TZ) == "minecraft:lava");
    cmd("t_p13");
    CHECK(w.getB(TX + 6, P, TZ) == "minecraft:stone_bricks" && w.getB(TX + 7, P, TZ) == "minecraft:air");
    cmd("t_wet");

    // T7 takes the centre bed away; after it a and b refuse to run.
    cmd("go_t_top");
    k0         = w.log.size();
    cmd("t_auto_c");
    bool doneC = w.advance(20 * 60 * 25, [&] { return w.seen("自动跑完了", k0); });
    auto lineC = w.startingWith({"T7 "}, k0);
    CHECK(doneC);
    CHECK(lineC.size() == 1u && has(lineC[0], "拆了中心床"));
    CHECK_EQ(w.getB(TX, 282, TZ), "minecraft:air");
    k0 = w.log.size();
    cmd("t_auto_b");
    CHECK(w.seen("中心床拆过了", k0));
    k0 = w.log.size();
    cmd("t_show");
    CHECK(w.seen("测试村结果一共 17 段", k0));
    auto verdict = w.startingWith({"中心在不在枕头上"}, k0);
    CHECK(verdict.size() == 1u && has(verdict[0], "测试村摆对了"));

    // Results survive leaving and re-entering the world.
    {
        Sites again(w);
        k0 = w.log.size();
        again.command("t_show", w.pl);
        CHECK(w.seen("测试村结果一共 17 段", k0));
    }

    // R1 once through (only that it reports).
    cmd("go_r1");
    cmd("r1_build");
    cmd("r1_drop");
    CHECK_EQ(w.count(GOLEM), 8);
    cmd("r1_check");
    CHECK(w.seen("R1 结果"));

    for (auto const& l : w.log) {
        bool bad = has(l, "出错了") || has(l, "不认识的指令") || has(l, "全失败了");
        if (bad) std::printf("    chat: %s\n", l.c_str());
        CHECK(!bad);
    }
    for (auto const& c : w.unknown) std::printf("    unknown command: %s\n", c.c_str());
    CHECK(w.unknown.empty());
    if (std::getenv("VV_VERBOSE")) std::printf("    fake world ran %.1f h (%llu ticks), %zu chat lines\n", w.t / 72000.0, static_cast<unsigned long long>(w.t), w.log.size());
    dump(linesA);
    dump(linesB);
    dump(lineC);
    dump(verdict);
}

TEST_CASE("ifd sites: manual changes are refused during an auto run; rebuilding stops it") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_t");
    cmd("t_build");
    cmd("t_v30");
    w.advance(20 * 200, [&] { return w.seen("30 个村民放完了"); });
    cmd("t_work");
    w.advance(20 * 60 * 30, [&] { return w.seen("刷出第一只了"); });
    cmd("t_auto_a");
    CHECK(w.seen("自动跑开始"));

    for (char const* m : {"t_wet", "t_p5", "t_fire", "t_lava", "t_start", "t_v10", "t_maps"}) {
        auto k0 = w.log.size();
        cmd(m);
        CHECK(w.seen("正在自动跑，先输 t_auto_stop", k0));
    }
    CHECK_EQ(w.getB(TX, P - 2, TZ), "minecraft:polished_andesite_slab"); // t_fire did not run
    CHECK_EQ(w.getB(TX + 9, P, TZ), "minecraft:stone_bricks");           // t_p5 did not run

    auto k0 = w.log.size();
    cmd("t_build");
    CHECK(w.seen("测试村重搭或拆了，自动跑停了", k0));
    k0 = w.log.size();
    w.advance(20 * 60);
    CHECK(!w.seen("自动跑第", k0));
}

TEST_CASE("ifd sites: villagers still waiting are dropped when the village is cleared") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_t");
    cmd("t_build");
    cmd("t_v30");
    auto k0 = w.log.size();
    cmd("t_v20");
    CHECK(w.seen("还在放村民", k0));
    w.advance(20 * 30);
    int placed = w.count(VILLAGER);
    CHECK(placed > 1 && placed < 30);
    cmd("t_clear");
    w.advance(20 * 200);
    CHECK_EQ(w.count(VILLAGER), placed); // the clear only empties blocks; nothing more is placed
    CHECK(!w.seen("村民放完了"));
}

TEST_CASE("ifd sites: go remembers where you came from; unknown names are reported") {
    FakeWorld w;
    Sites     s(w);
    w.sites = &s;
    w.pl    = {100.5, 64, -20.5};
    s.command("go_r2", w.pl);
    CHECK(std::abs(w.pl.z - 80.5) < 0.01);
    s.command("go_t", w.pl); // between sites: the first place stays remembered
    s.command("back", w.pl);
    CHECK(std::abs(w.pl.x - 100.5) < 0.01 && std::abs(w.pl.z - -20.5) < 0.01);
    s.command("t_nope", w.pl);
    CHECK(w.seen("不认识的指令：t_nope"));
    CHECK(std::find(Sites::names().begin(), Sites::names().end(), "t_p5") != Sites::names().end());
    CHECK_EQ(Sites::names().size(), 108u); // 12-05: 13 small village names; 12-05 second trial: r5_rod; 12-06: mobs; 12-06 evening: t8_start -> t8_far, t8_out, t8_portal; 12-07: t8_late, t8_drop, t8_portal taken out; 12-09: 11 T14 names
}

TEST_CASE("ifd sites: R4 builds the villager safety stand; building again replaces the test villagers") {
    FakeWorld w;
    Sites     s(w);
    w.sites = &s;
    s.command("r4_build", w.pl);
    CHECK(w.seen("人不在场地旁边，先输 go_r4"));
    s.command("go_r4", w.pl);
    CHECK(std::abs(w.pl.z - 216.5) < 0.01);
    s.command("r4_build", w.pl);
    CHECK(w.seen("R4 搭好了"));
    CHECK_EQ(w.count(VILLAGER), 4);
    CHECK_EQ(w.getB(2998, P + 1, 241), "minecraft:glass");        // the closed cell
    CHECK_EQ(w.getB(3004, P + 1, 241), "minecraft:air");          // the control cell, open to the south
    CHECK_EQ(w.getB(3015, P + 3, 240), "minecraft:stone_bricks"); // lightning: ceiling two above the feet (survival Y122)
    CHECK_EQ(w.getB(3015, P + 4, 240), "minecraft:air");          // Y123
    CHECK_EQ(w.getB(3015, P + 5, 240), "minecraft:stone_bricks"); // platform (Y124)
    CHECK_EQ(w.getB(3015, P + 6, 240), "minecraft:water");        // water on it (Y125)
    // R5's lightning rods stand on the floor north of the lightning cell, the stand's side (12-05 trial: they were behind it):
    // touching it, then 2, 4, 6 blocks apart. The floor no longer reaches 248.
    CHECK_EQ(w.getB(3015, P + 1, 239), "minecraft:glass");
    CHECK_EQ(w.getB(3015, P, 248), "minecraft:air");
    for (int z : {238, 236, 234, 232}) {
        CHECK_EQ(w.getB(3015, P, z), "minecraft:stone_bricks");
        CHECK_EQ(w.getB(3015, P + 1, z), "minecraft:air");
        CHECK_EQ(w.getB(3015, P + 2, z), "minecraft:air");
    }
    w.spawn("minecraft:witch", {3015.5, P + 1.0, 240.5});         // a test villager struck by lightning
    s.command("r4_build", w.pl);
    CHECK_EQ(w.count(VILLAGER), 4);
    CHECK_EQ(w.count("minecraft:witch"), 0);
    s.command("r4_clear", w.pl);
    CHECK_EQ(w.count(VILLAGER), 0);
    CHECK_EQ(w.getB(3015, P + 6, 240), "minecraft:air");
    CHECK(w.unknown.empty());
}

namespace {

// Test village with 10 villagers at work (one golem place) and the T8 runway, the player on the T8 stand.
void t8Ready(FakeWorld& w, Sites& s) {
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_t");
    cmd("t_build");
    cmd("t_v10");
    w.advance(20 * 200, [&] { return w.seen("10 个村民放完了"); });
    cmd("t_work");
    cmd("go_t8");
    cmd("t8_build");
}

int golemsIn(FakeWorld const& w, double minX) {
    return static_cast<int>(std::count_if(w.ents.begin(), w.ents.end(), [&](auto const& kv) { return kv.second.type == GOLEM && kv.second.pos.x > minX; }));
}

} // namespace

// 12-06 evening: the runway steps never left simulation distance 12; three holds of 25 minutes took their place.
TEST_CASE("ifd sites: T8 far cages a golem for 25 minutes; still listed, the village spawns none; out goes on with the same golem") {
    FakeWorld w;
    w.fakeLeave = 1e9; // fake rule: never leaves the list
    Sites s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    t8Ready(w, s);
    CHECK(std::abs(w.pl.x - 3061.5) < 0.01 && std::abs(w.pl.z - -159.5) < 0.01);
    CHECK_EQ(w.getB(3155, P + 1, TZ), "minecraft:glass"); // the cage's west wall
    CHECK_EQ(w.getB(3165, P, TZ), "minecraft:glass");
    cmd("t8_far");
    CHECK(w.seen("T8 远处：等测试村刷下一只铁傀儡，刷出来先关进跑道东头的笼子"));
    w.advance(20L * 60 * 20, [&] { return w.seen("开始等 25 分钟"); });
    CHECK(w.seen("抓到一只，关进笼子了，等它进名单"));
    CHECK(w.seen("关在笼子里（盒子外约 130 格），人在 go_t8，都在模拟距离里"));
    CHECK_EQ(golemsIn(w, 3155), 1);
    // While a hold runs, the test village's villagers are not changed.
    auto k0 = w.log.size();
    cmd("t_v30");
    CHECK(w.seen("T8 在等，换村民会改掉正在测的村子，先输 t8_stop", k0));
    CHECK_EQ(w.count(VILLAGER), 10);
    k0 = w.log.size();
    w.advance(20L * 60 * 24);
    CHECK(!w.seen("等满 25 分钟", k0)); // not before the 25 minutes are up
    w.advance(20L * 90, [&] { return w.seen("等满 25 分钟", k0); });
    CHECK(w.seen("等满 25 分钟，测试村没刷下一只，名单上还有关着的那只", k0));
    CHECK(w.seen("下一处：t8_out", k0));
    CHECK_EQ(w.count(GOLEM), 1); // nothing else spawned
    auto const& r = w.streams["tests"].back();
    CHECK(r.value("kind", "") == "t8");
    CHECK(r.value("where", "") == "far");
    CHECK(r.value("result", "") == "none");
    CHECK(r.value("seconds", 0) >= 1500);
    CHECK(r.value("listedAtEnd", false));
    CHECK(!r.value("away", true));
    CHECK(!r.contains("offSec"));
    // t8_out takes the same caged golem on: no new one is waited for.
    k0 = w.log.size();
    cmd("t8_out");
    CHECK(!w.seen("等测试村刷下一只", k0));
    CHECK(w.seen("人送到测试村西边了", k0));
    CHECK(std::abs(w.pl.x - 2940.5) < 0.01 && std::abs(w.pl.z - -159.5) < 0.01);
    cmd("t8_stop");
    CHECK(w.seen("T8 停了，关着的那只留着"));
    cmd("go_t8");
    cmd("t8_clear");
    CHECK(w.seen("T8 跑道拆掉了，关着的那只也清掉了"));
    CHECK_EQ(w.count(GOLEM), 0);
    CHECK_EQ(w.getB(3155, P + 1, TZ), "minecraft:air");
    for (auto const& l : w.log) CHECK(!has(l, "出错了") && !has(l, "全失败了"));
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd sites: T8 out sends the player west of the village; the caged golem drops off the list and the next one spawns") {
    FakeWorld w;
    w.fakeLeave = 1e9;
    Sites s(w);
    w.sites = &s;
    t8Ready(w, s);
    // Fake rule: with the player out at go_t8_out, a golem in the cage drops off the list after 30 seconds.
    std::uint64_t outAt = 0;
    w.onSim             = [&] {
        if (w.pl.x > 2950) {
            outAt = 0;
            return;
        }
        if (!outAt) outAt = w.t;
        if (w.t - outAt < 600) return;
        std::erase_if(w.listed, [&](std::int64_t id) {
            auto it = w.ents.find(id);
            return it != w.ents.end() && it->second.pos.x > 3155;
        });
    };
    s.command("t8_out", w.pl);
    w.advance(20L * 60 * 20, [&] { return w.seen("开始等 25 分钟"); });
    CHECK(w.seen("人送到测试村西边了：笼子离这里 14 个区块，在模拟距离 12 外面；平台看得见，别走开"));
    CHECK(std::abs(w.pl.x - 2940.5) < 0.01);
    auto k0 = w.log.size();
    w.advance(20L * 60 * 25, [&] { return w.seen("刷出下一只了", k0); });
    CHECK(w.seen("名单上没它了（「傀儡」该变 0），接着看刷不刷下一只", k0));
    CHECK(w.seen("测试村刷出下一只了，那时名单上已经没有关着的那只", k0));
    CHECK(w.seen("回看台：/ifd go_t8", k0));
    CHECK(w.seen("下一处：t8_late", k0));
    CHECK(!w.seen("人离开看台了", k0));
    auto const& r = w.streams["tests"].back();
    CHECK(r.value("where", "") == "out");
    CHECK(r.value("result", "") == "spawned");
    CHECK(!r.value("listedAtEnd", true));
    CHECK(r.value("offSec", 0) >= 29);
    CHECK(r.value("offSec", 0) <= 32);
    CHECK(r.value("seconds", 0) >= r.value("offSec", 0));
    CHECK(w.unknown.empty());
}

// 12-07: the control for 12-06's two results. A golem moved far the instant it spawned dropped off the list, one walked out
// step by step did not. This one settles by the village first and then goes in a single teleport.
TEST_CASE("ifd sites: T8 late keeps a new golem by the village 30 seconds, then one teleport to the cage") {
    FakeWorld w;
    w.fakeLeave = 1e9;
    Sites s(w);
    w.sites = &s;
    t8Ready(w, s);
    CHECK_EQ(w.getB(3018, P + 1, TZ), "minecraft:glass"); // the pen by the village
    CHECK_EQ(w.getB(3022, P + 2, TZ), "minecraft:glass");
    std::uint64_t penAt = 0, cageAt = 0;
    w.onSim = [&] {
        for (auto const& [id, e] : w.ents) {
            if (e.type != GOLEM) continue;
            if (!penAt && e.pos.x > 3018 && e.pos.x < 3022) penAt = w.t;
            if (!cageAt && e.pos.x > 3155) cageAt = w.t;
        }
        // Fake rule: a golem in the cage drops off the list.
        std::erase_if(w.listed, [&](std::int64_t id) {
            auto it = w.ents.find(id);
            return it != w.ents.end() && it->second.pos.x > 3155;
        });
    };
    s.command("t8_late", w.pl);
    CHECK(w.seen("T8 晚送：等测试村刷下一只铁傀儡，刷出来先放进村边的围栏"));
    w.advance(20L * 60 * 20, [&] { return w.seen("开始等 25 分钟"); });
    CHECK(w.seen("抓到一只，放进村边的围栏了，等它进名单"));
    CHECK(w.seen("进名单了，在村边再待 30 秒"));
    CHECK(w.seen("在村边待满 30 秒还在名单上，一步传到跑道东头的笼子（盒子外约 130 格）"));
    w.advance(20);
    CHECK(penAt > 0 && cageAt >= penAt + 600);
    auto k0 = w.log.size();
    w.advance(20L * 60 * 25, [&] { return w.seen("刷出下一只了", k0); });
    CHECK(w.seen("下一项：t8_drop（想再测一次就再输 t8_late）", k0));
    auto const& r = w.streams["tests"].back();
    CHECK(r.value("where", "") == "late");
    CHECK(r.value("result", "") == "spawned");
    CHECK(r.contains("offSec"));
    // A second go takes a fresh golem, never the one in the cage.
    k0 = w.log.size();
    s.command("t8_late", w.pl);
    CHECK(w.seen("笼子里那只不在名单上了，清掉换一只", k0));
    CHECK(w.seen("等测试村刷下一只铁傀儡", k0));
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd sites: T8 late notes a golem that drops off while still by the village, and takes the next one") {
    FakeWorld w;
    w.fakeLeave = 1e9;
    Sites s(w);
    w.sites = &s;
    t8Ready(w, s);
    std::uint64_t penAt = 0;
    w.onSim = [&] {
        for (auto const& [id, e] : w.ents) {
            if (!penAt && e.type == GOLEM && e.pos.x > 3018 && e.pos.x < 3022) penAt = w.t;
        }
        if (penAt && w.t > penAt + 100) {
            std::erase_if(w.listed, [&](std::int64_t id) {
                auto it = w.ents.find(id);
                return it != w.ents.end() && it->second.pos.x > 3018 && it->second.pos.x < 3022;
            });
        }
    };
    s.command("t8_late", w.pl);
    w.advance(20L * 60 * 20, [&] { return w.seen("在村边就掉出名单了"); });
    CHECK(w.seen("在村边就掉出名单了，记一笔，清掉等下一只"));
    CHECK(!w.seen("开始等 25 分钟"));
    auto const& r = w.streams["tests"].back();
    CHECK(r.value("where", "") == "late");
    CHECK(r.value("result", "") == "dropped_near");
    s.command("t8_stop", w.pl);
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd sites: T8 late asks for a rebuild on a runway without the pen") {
    FakeWorld w;
    w.fakeLeave = 1e9;
    Sites s(w);
    w.sites = &s;
    t8Ready(w, s);
    w.setB(3018, P + 1, TZ, "minecraft:air");
    auto k0 = w.log.size();
    s.command("t8_late", w.pl);
    CHECK(w.seen("跑道是旧的，没有村边的围栏，先输 t8_build", k0));
}

// Fake rule for the drop: a golem in the shaft with nothing under it falls two blocks a tick.
static void fallInShaft(FakeWorld& w) {
    for (auto& [id, e] : w.ents) {
        if (e.type != GOLEM || e.pos.x < 3016 || e.pos.x > 3025) continue;
        for (int i = 0; i < 2; ++i) {
            auto under = w.getB(static_cast<int>(std::floor(e.pos.x)), static_cast<int>(std::floor(e.pos.y)) - 1, static_cast<int>(std::floor(e.pos.z)));
            if (under != "minecraft:air") break;
            e.pos.y -= 1;
        }
    }
}

TEST_CASE("ifd sites: T8 drop opens the pen floor after 30 seconds; still listed at the bottom after 25 minutes") {
    FakeWorld w;
    w.fakeLeave = 1e9;
    Sites s(w);
    w.sites = &s;
    t8Ready(w, s);
    w.onSim = [&] { fallInShaft(w); };
    s.command("t8_drop", w.pl);
    w.advance(20L * 60 * 20, [&] { return w.seen("开始等 25 分钟"); });
    CHECK(w.seen("撤掉脚下的地板，让它掉 66 格（比中心床低 61 格）"));
    w.advance(200);
    CHECK(w.seen("落到底了"));
    CHECK_EQ(w.getB(3020, P - 66, TZ), "minecraft:glass");
    CHECK_EQ(w.getB(3020, P, TZ), "minecraft:glass"); // the pen floor is back
    auto k0 = w.log.size();
    w.advance(20L * 60 * 26, [&] { return w.seen("等满 25 分钟", k0); });
    CHECK(w.seen("掉 66 格（村庄范围下面 49 格）还占名额；t8_clear 拆跑道", k0));
    auto const& r = w.streams["tests"].back();
    CHECK(r.value("where", "") == "drop");
    CHECK_EQ(r.value("depth", 0), 66);
    CHECK(r.value("landed", false));
    CHECK(r.value("listedAtEnd", false));
    s.command("t8_clear", w.pl);
    CHECK_EQ(w.getB(3020, P - 66, TZ), "minecraft:air");
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd sites: T8 drop says the fall freed the place when the golem leaves the list and the next one spawns") {
    FakeWorld w;
    w.fakeLeave = 1e9;
    Sites s(w);
    w.sites = &s;
    t8Ready(w, s);
    // Fake rule: a golem below y=270 (under the village box) drops off the list.
    w.onSim = [&] {
        fallInShaft(w);
        std::erase_if(w.listed, [&](std::int64_t id) {
            auto it = w.ents.find(id);
            return it != w.ents.end() && it->second.pos.y < 270;
        });
    };
    s.command("t8_drop", w.pl);
    w.advance(20L * 60 * 40, [&] { return w.seen("刷出下一只了"); });
    CHECK(w.seen("掉 66 格（村庄范围下面 49 格）不占了；t8_clear 拆跑道"));
    CHECK(!w.streams["tests"].back().value("listedAtEnd", true));
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd sites: T8 records a held golem that dies during a hold, and asks for 10 villagers") {
    FakeWorld w;
    w.fakeLeave = 1e9;
    Sites s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    t8Ready(w, s);
    cmd("t8_far");
    w.advance(20L * 60 * 20, [&] { return w.seen("开始等 25 分钟"); });
    for (auto const& [id, e] : w.ents) {
        if (e.type == GOLEM) {
            w.kill(id, "entity_attack");
            break;
        }
    }
    auto k0 = w.log.size();
    w.advance(40);
    CHECK(w.seen("关着的那只死了（entity_attack），这段停了，重输一次", k0));
    auto const& r = w.streams["tests"].back();
    CHECK(r.value("where", "") == "far");
    CHECK(r.value("result", "") == "died");
    // 30 villagers: three places, a held golem would not block the village.
    cmd("go_t");
    cmd("t_v30");
    w.advance(20 * 200, [&] { return w.seen("30 个村民放完了"); });
    cmd("go_t8");
    k0 = w.log.size();
    cmd("t8_far");
    CHECK(w.seen("要 10 个村民（名额 1 个），现在 30 个，先 go_t、t_v10", k0));
}

TEST_CASE("ifd sites: t_v30 stops the moment the player flies off, says so, and goes on when they are back, skipping none") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_t");
    cmd("t_build");
    cmd("t_v30");
    w.advance(20 * 60); // 10 s for the first, then one every 5 s: 10 in
    int before = w.count(VILLAGER);
    CHECK(before > 5 && before < 15);
    cmd("go_t8"); // flies off to the T8 stand, out of the test village's reach
    auto k0 = w.log.size();
    w.advance(20 * 6);
    CHECK(w.seen("人走远了，先停下，回测试村旁边接着放", k0)); // said at once, not at the end
    w.advance(20 * 200);
    CHECK_EQ(w.count(VILLAGER), before);                // nothing placed while away, nothing skipped
    CHECK_EQ(std::count_if(w.log.begin() + static_cast<std::ptrdiff_t>(k0), w.log.end(), [](auto const& l) { return has(l, "人走远了"); }), 1);
    CHECK(!w.seen("放完了", k0));
    k0 = w.log.size();
    cmd("t_v30");
    CHECK(w.seen("人不在测试村旁边，先输 go_t", k0)); // typed while away: the waiting fill is left as it is
    // Back by the village: it goes on by itself and puts every one in.
    cmd("go_t");
    k0 = w.log.size();
    w.advance(20 * 200, [&] { return w.seen("30 个村民放完了", k0); });
    CHECK(w.seen("回来了，接着放", k0));
    CHECK(w.seen("30 个村民放完了，输 t_work 让他们上班", k0));
    CHECK_EQ(w.count(VILLAGER), 30);
    CHECK_EQ(w.countBlocks("minecraft:bed"), 30);
    CHECK_EQ(w.countBlocks("minecraft:brewing_stand"), 30);
}

TEST_CASE("ifd sites: leaving before the beds go down waits; the beds go in when the player is back") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_t");
    cmd("t_build");
    cmd("t_v30");
    cmd("go_t8");
    w.advance(20 * 30);
    CHECK(w.seen("人走远了，先停下，回测试村旁边接着放"));
    CHECK_EQ(w.count(VILLAGER), 1);
    CHECK_EQ(w.countBlocks("minecraft:bed"), 1);
    cmd("go_t");
    w.advance(20 * 200, [&] { return w.seen("30 个村民放完了"); });
    CHECK(w.seen("中心床认上了"));
    CHECK_EQ(w.countBlocks("minecraft:bed"), 30);
    CHECK_EQ(w.count(VILLAGER), 30);
}

TEST_CASE("ifd sites: a villager that never shows up is reported as missing at the end") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_t");
    cmd("t_build");
    cmd("t_v30");
    int  seen = 0;
    w.onSim   = [&] { // fake rule: the 5th villager placed vanishes at once
        int n = w.count(VILLAGER);
        if (n == 5 && seen < 5) {
            for (auto it = w.ents.begin(); it != w.ents.end(); ++it) {
                if (it->second.type == VILLAGER && it->first == w.nextId - 1) {
                    w.ents.erase(it);
                    break;
                }
            }
        }
        seen = std::max(seen, n);
    };
    w.advance(20 * 200, [&] { return w.seen("少了"); });
    CHECK(w.seen("测试村现在 29 个村民，少了 1 个"));
    CHECK(w.seen("再输 t_v30 补上"));
}

TEST_CASE("ifd sites: R1 has a sixth pit, a lit soul campfire without lava, and times its golem") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_r1");
    CHECK(std::abs(w.pl.x - 3030.5) < 0.01 && std::abs(w.pl.z - -38.5) < 0.01); // 12-05 evening: the middle of the eight pits
    cmd("r1_build");
    CHECK(w.seen("往八个坑里丢铁傀儡"));
    CHECK_EQ(w.getB(3048, P - 2, 0), "minecraft:soul_campfire");
    CHECK(has(w.states[{3048, P - 2, 0}], "\"extinguished\"=false"));
    CHECK_EQ(w.getB(3048, P - 1, 0), "minecraft:air"); // no lava in this pit
    CHECK_EQ(w.getB(3048, P - 4, 0), "minecraft:chest");
    CHECK_EQ(w.getB(3036, P - 2, 0), "minecraft:magma"); // the fifth pit is where it was
    // 12-05 second trial: the second pit holds its lava on signs, one layer up; the golem stands on the stone bricks below.
    for (int dx = -1; dx <= 1; ++dx)
        for (int dz = -1; dz <= 1; ++dz) {
            CHECK_EQ(w.getB(3000 + dx, P, dz), "minecraft:lava");
            CHECK_EQ(w.getB(3000 + dx, P - 1, dz), "minecraft:crimson_standing_sign");
            CHECK_EQ(w.getB(3000 + dx, P - 2, dz), "minecraft:stone_bricks");
        }
    CHECK_EQ(w.getB(3000, P, 2), "minecraft:stone_bricks"); // the platform round the lava keeps it in
    CHECK_EQ(w.getB(2988, P - 1, 0), "minecraft:lava");      // the slab pit's lava is where it was
    // 12-05: under the stone bricks and the magma, rails with a minecart with hopper on each, hoppers under them, chest below.
    CHECK_EQ(w.count("minecraft:hopper_minecart"), 20); // 9 + 9 standing, 1 + 1 sliding (12-05 evening)
    CHECK(!w.seen("矿车有"));
    for (int x : {3000, 3036}) {
        for (int dx = -1; dx <= 1; ++dx)
            for (int dz = -1; dz <= 1; ++dz) {
                CHECK_EQ(w.getB(x + dx, P - 3, dz), "minecraft:rail");
                CHECK_EQ(w.getB(x + dx, P - 4, dz), "minecraft:hopper");
            }
        CHECK_EQ(w.getB(x, P - 5, 0), "minecraft:chest");
    }
    CHECK_EQ(w.getB(2988, P - 3, 0), "minecraft:hopper"); // the slab pit keeps its hoppers right under the slabs
    // What is still in a cart counts too, said apart.
    for (auto const& [id, e] : w.ents) {
        if (e.type == "minecraft:hopper_minecart" && std::abs(e.pos.x - 3000.5) < 0.01 && std::abs(e.pos.z - 0.5) < 0.01) w.cartBoxes[id].iron = 2;
    }
    w.boxes[{3000, P - 5, 0}].iron = 1;
    // Building again does not stack carts on carts.
    cmd("r1_build");
    CHECK_EQ(w.count("minecraft:hopper_minecart"), 20);
    for (auto const& [id, e] : w.ents) {
        if (e.type == "minecraft:hopper_minecart" && std::abs(e.pos.x - 3000.5) < 0.01 && std::abs(e.pos.z - 0.5) < 0.01) w.cartBoxes[id].iron = 2;
    }
    cmd("r1_drop");
    CHECK_EQ(w.count(GOLEM), 8);
    std::int64_t soul = 0;
    for (auto const& [id, e] : w.ents) {
        if (e.type == GOLEM && std::abs(e.pos.x - 3048.5) < 0.01) soul = id;
    }
    CHECK(soul != 0);
    w.advance(499);
    w.kill(soul, "fire");
    w.advance(2);
    cmd("r1_check");
    CHECK(w.seen("灵魂营火（不放岩浆）：丢了 1 只，死了 1 只，平均 25 秒死，最慢 25 秒"));
    CHECK(w.seen("岩浆块（不放岩浆）：丢了 1 只，死了 0 只"));
    CHECK(w.seen("告示牌托岩浆：丢了 1 只，死了 0 只，还有 1 只没死，铁锭 3、虞美人 0，矿车 9 辆、车里还有铁锭 2"));
    CHECK(w.seen("岩浆块（不放岩浆）：丢了 1 只，死了 0 只，还有 1 只没死，铁锭 0、虞美人 0，矿车 9 辆、车里还有铁锭 0"));
    CHECK(w.streams["tests"].back().value("kind", "") == "r1"); // the whole reading is kept too
    CHECK_EQ(w.streams["tests"].back()["pits"].size(), 8u);
    cmd("r1_clear");
    CHECK_EQ(w.getB(3048, P - 2, 0), "minecraft:air");
    CHECK_EQ(w.count("minecraft:hopper_minecart"), 0);
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd sites: R1's two slide pits lay one S-shaped route under the 3x3, count the one cart's iron, and say when it stops") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_r1");
    cmd("r1_build");
    w.advance(15); // the rails are read back half a second after building
    CHECK(!w.seen("方向不对") && !w.seen("没通电") && !w.seen("应该是 1 辆"));
    for (int x : {3060, 3072}) {
        std::set<std::pair<int, int>> cells;
        for (std::size_t r = 0; r < std::size(d::kR1SlideRoute); ++r) {
            auto const& c = d::kR1SlideRoute[r];
            cells.insert({c.x, c.z});
            CHECK_EQ(w.getB(x + c.x, P - 3, c.z), d::kR1SlidePowered[r] ? "minecraft:golden_rail" : "minecraft:rail");
            CHECK(has(w.states[{x + c.x, P - 3, c.z}], std::format("\"rail_direction\"={}", d::kR1SlideDir[r])));
            CHECK_EQ(w.getB(x + c.x, P - 4, c.z), d::kR1SlidePowered[r] ? "minecraft:redstone_block" : "minecraft:stone_bricks");
        }
        CHECK_EQ(cells.size(), 9u); // every cell of the 3x3 once
        CHECK_EQ(w.getB(x - 2, P - 3, -1), "minecraft:stone_bricks"); // the west end pushes off stone, not glass
        CHECK_EQ(w.getB(x + 2, P - 3, 1), "minecraft:stone_bricks");
        CHECK_EQ(w.getB(x - 2, P - 3, 0), "minecraft:glass");
        CHECK_EQ(w.getB(x, P - 5, 0), "minecraft:stone_bricks"); // no chest
        CHECK_EQ(w.countBlocks("minecraft:hopper"), 9 * 6);       // only the six old pits have hoppers
    }
    CHECK_EQ(w.getB(3060, P, 0), "minecraft:lava");                          // G: signs hold lava, like B (12-05 second trial)
    CHECK_EQ(w.getB(3060, P - 1, 0), "minecraft:crimson_standing_sign");
    CHECK_EQ(w.getB(3072, P - 2, 0), "minecraft:magma");  // H: magma, no lava, like E
    CHECK_EQ(w.getB(3072, P - 1, 0), "minecraft:air");
    // The fake carts never move: after 5 s by R1 each slide pit says so once, and records it.
    w.advance(20 * 6);
    CHECK(w.seen("告示牌滑动矿车坑的矿车停了，在 (3059.5, -0.5)"));
    CHECK(w.seen("岩浆块滑动矿车坑的矿车停了"));
    CHECK(w.streams["tests"].back().value("kind", "") == "r1_slide_stopped");
    std::int64_t g = 0;
    for (auto& [id, e] : w.ents) {
        if (e.type == "minecraft:hopper_minecart" && std::abs(e.pos.x - 3059.5) < 0.01) {
            g                   = id;
            w.cartBoxes[id].iron = 4;
            e.pos.x += 1; // it runs again
        }
    }
    CHECK(g != 0);
    w.advance(25);
    CHECK(w.seen("告示牌滑动矿车坑的矿车又跑起来了"));
    w.cartsInBlocks = true; // 12-05 third trial: the cart read again through the floor blocks gave 65 iron for 13
    cmd("r1_check");
    CHECK(w.seen("告示牌托岩浆（滑动矿车）：丢了 0 只，死了 0 只，铁锭 4、虞美人 0，滑动矿车在跑，车在 (3060.5, -0.5)"));
    CHECK(w.seen("岩浆块（不放岩浆，滑动矿车）：丢了 0 只，死了 0 只，铁锭 0、虞美人 0，滑动矿车停着，"));
    // A cart that went missing is said as it is.
    w.ents.erase(g);
    auto k0 = w.log.size();
    cmd("r1_check");
    CHECK(w.seen("告示牌托岩浆（滑动矿车）：丢了 0 只，死了 0 只，铁锭 0、虞美人 0，没找到滑动矿车", k0));
    cmd("r1_clear");
    CHECK_EQ(w.getB(3060, P - 4, -1), "minecraft:air"); // the redstone blocks go too
    CHECK_EQ(w.count("minecraft:hopper_minecart"), 0);
    k0 = w.log.size();
    w.advance(20 * 10);
    CHECK(!w.seen("停了", k0)); // nothing watched once R1 is cleared
    CHECK(w.unknown.empty());
}

namespace {
std::int64_t golemAt(FakeWorld const& w, double x) {
    for (auto const& [id, e] : w.ents) {
        if (e.type == GOLEM && std::abs(e.pos.x - x) < 0.6) return id;
    }
    return 0;
}
} // namespace

TEST_CASE("ifd sites: r1_drop skips a pit whose golem is alive, and each R1 golem's death counts once") {
    // 12-05 second trial: the two magma pits read 4 deaths for 3 golems dropped. A dead golem still lying in a pit when the
    // next round came must not be taken for the new one, and a death reported again must not count twice.
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_r1");
    cmd("r1_build");
    cmd("r1_drop");
    CHECK_EQ(w.count(GOLEM), 8);
    w.advance(2);
    // Every pit but the two magma ones dies; the magma ones are still burning.
    for (int x : {2988, 3000, 3012, 3024, 3048, 3060}) w.kill(golemAt(w, x + 0.5), "lava");
    w.advance(2);
    auto k0 = w.log.size();
    cmd("r1_drop");
    CHECK(w.seen("丢了 6 只，岩浆块、岩浆块滑动矿车上一只还没死，这次没丢", k0));
    CHECK_EQ(w.count(GOLEM), 8);
    // The magma pit's golem dies; its body is still there (lying at the pit floor, 2 below the summon point) at the next drop.
    auto e1 = golemAt(w, 3036.5);
    w.kill(e1, "magma");
    w.ents[e1] = {GOLEM, {3036.5, P - 1.0, 0.5}};
    w.advance(2);
    k0 = w.log.size();
    cmd("r1_drop");
    CHECK(w.seen("岩浆块滑动矿车上一只还没死", k0)); // H still waits; E gets a new one
    std::int64_t e2 = 0;
    for (auto const& [id, e] : w.ents) {
        if (e.type == GOLEM && std::abs(e.pos.x - 3036.5) < 0.1 && e.pos.y > P) e2 = id;
    }
    CHECK(e2 != 0 && e2 != e1);
    w.dieEvents.emplace_back(e1, "magma"); // the body's death reported a second time
    w.ents.erase(e1);
    w.kill(e2, "magma");
    w.advance(2);
    // A golem that did not come from r1_drop (summoned by hand into the slab pit).
    w.spawn(GOLEM, {2988.5, P - 1.0, 0.5});
    w.advance(2);
    while (auto id = golemAt(w, 2988.5)) w.kill(id, "lava"); // the second round's golem and the one by hand
    w.advance(2);
    // What dropped in the second pit, and is still lying on the stone under the signs.
    w.drop({3000.5, P - 1.0, 0.5}, "minecraft:iron_ingot", 4);
    w.drop({3000.6, P - 1.0, 0.4}, "minecraft:poppy", 1);
    k0 = w.log.size();
    cmd("r1_check");
    CHECK(w.seen("岩浆块（不放岩浆）：丢了 2 只，死了 2 只，平均", k0));
    CHECK(!w.seen("报了两次死", k0)); // 12-05 third trial: kept in the record only
    CHECK(w.seen("下半砖：丢了 2 只，死了 3 只，平均", k0));
    CHECK(w.seen("其中 1 只不是 r1_drop 丢的", k0));
    CHECK(w.seen("掉出来铁锭 4、虞美人 1，坑里还躺着铁锭 4", k0));
    CHECK(w.seen("岩浆块（不放岩浆，滑动矿车）：丢了 1 只，死了 0 只，还有 1 只没死", k0));
    int deaths = 0;
    for (auto const& r : w.streams["tests"]) deaths += r.value("kind", "") == "r1_death" ? 1 : 0;
    CHECK_EQ(deaths, 6 + 2 + 2); // each golem once: round one's six, the magma pit's two, the slab pit's two
    auto const& last = w.streams["tests"].back();
    CHECK(last.value("kind", "") == "r1");
    auto const& b = last["pits"][1];
    CHECK(b.value("dropIron", 0) == 4 && b.value("lyingIron", 0) == 4 && b.value("label", "") == "告示牌托岩浆");
    CHECK(last["pits"][4].value("again", 0) == 1);
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd sites: r5_rod puts a new villager in, a rod at the next gap, strikes it, reads the cell and takes the rod away") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_r4");
    cmd("r5_rod");
    CHECK(w.seen("测试台还没搭，先输 r4_build"));
    cmd("r4_build");
    // Fake rule: a bolt within 4 blocks of the cell turns the villager in it into a witch; the bolt is gone next tick.
    w.onSim = [&] {
        std::vector<std::int64_t> bolts;
        for (auto const& [id, e] : w.ents) {
            if (e.type == "minecraft:lightning_bolt") bolts.push_back(id);
        }
        for (auto id : bolts) {
            bool close = std::abs(w.ents[id].pos.z - 240.5) <= 4.1;
            w.ents.erase(id);
            if (!close) continue;
            for (auto& [vid, v] : w.ents) {
                if (v.type == VILLAGER && std::abs(v.pos.x - 3015.5) < 0.6 && std::abs(v.pos.z - 240.5) < 0.6) v.type = "minecraft:witch";
            }
        }
    };
    char const* want[] = {"隔 6 格：还是村民", "隔 4 格：还是村民", "隔 2 格：变成女巫了", "贴着：变成女巫了"};
    int const   rodZ[] = {232, 234, 236, 238};
    for (int i = 0; i < 4; ++i) {
        auto k0 = w.log.size();
        cmd("r5_rod");
        if (i == 0) {
            cmd("r5_rod");
            CHECK(w.seen("这一档还没读完，等它说完", k0));
        }
        w.advance(21);
        CHECK_EQ(w.getB(3015, P + 1, rodZ[i]), "minecraft:lightning_rod");
        CHECK(has(w.states[{3015, P + 1, rodZ[i]}], "\"facing_direction\"=1"));
        w.advance(20 * 4);
        CHECK(w.seen(want[i], k0));
        CHECK_EQ(w.getB(3015, P + 1, rodZ[i]), "minecraft:air"); // taken away again
        CHECK_EQ(w.count(VILLAGER) + w.count("minecraft:witch"), 4); // one in the lightning cell, three elsewhere
        auto const& r = w.streams["tests"].back();
        CHECK(r.value("kind", "") == "r5" && r.value("gap", -1) == d::kR5Gaps[i]);
    }
    CHECK(w.seen("四档做完了"));
    CHECK(w.seen("下一档隔 4 格，输 r5_rod"));
    // Again: from the farthest, with a new villager (the witch goes).
    auto k0 = w.log.size();
    cmd("r5_rod");
    w.advance(20 * 5);
    CHECK(w.seen("隔 6 格：还是村民", k0));
    CHECK_EQ(w.count("minecraft:witch"), 0);
    CHECK(w.unknown.empty());
}

namespace {

// R7's fake redstone: a side's piston head comes and goes (every 8 ticks) when its piston and both observers carry the
// states listed in `works` for that side; a redstone block by the dispenser shoots what it holds into the pit.
struct R7Rule {
    FakeWorld&                                       w;
    std::map<std::tuple<int, int, int>, std::string> works;
    std::vector<int>                                 sides{0, 1, 2, 3};

    void learn(std::span<std::string_view const> lines) {
        for (auto line : lines) {
            auto a = words(std::string(line));
            works[{std::stoi(a[1]), std::stoi(a[2]), std::stoi(a[3])}] = a[5];
        }
    }
    // The side's piston and observers carry exactly the states of these two sets.
    bool placed(int i, int pistons, int observers) const {
        for (auto line : {d::kR7Pistons[pistons][i], d::kR7Obs[observers][2 * i], d::kR7Obs[observers][2 * i + 1]}) {
            auto a  = words(std::string(line));
            auto st = w.states.find(std::make_tuple(std::stoi(a[1]), std::stoi(a[2]), std::stoi(a[3])));
            if (st == w.states.end() || st->second != a[5]) return false;
        }
        return true;
    }
    bool sideWorks(int i, int pistons, int observers) const {
        for (auto line : {d::kR7Pistons[pistons][i], d::kR7Obs[observers][2 * i], d::kR7Obs[observers][2 * i + 1]}) {
            auto a   = words(std::string(line));
            auto key = std::make_tuple(std::stoi(a[1]), std::stoi(a[2]), std::stoi(a[3]));
            auto st  = w.states.find(key);
            auto ok  = works.find(key);
            if (st == w.states.end() || ok == works.end() || st->second != ok->second) return false;
        }
        return true;
    }
    int outwardPistons = -1; // 12-05: with this piston set (and the observers that work) the heads come out behind the pistons
    void tick(int pistons, int observers) {
        for (int i = 0; i < 4; ++i) {
            bool on  = std::find(sides.begin(), sides.end(), i) != sides.end() && sideWorks(i, pistons, observers);
            bool out = outwardPistons >= 0 && placed(i, outwardPistons, observers);
            auto const& h = d::kR7Heads[i];
            auto const& b = d::kR7Behind[i];
            // a clock that stops (observers taken away) leaves the head pulled back
            w.setB(h.x, d::kR7F, h.z, on && w.t % 8 < 4 ? "minecraft:piston_arm_collision" : w.getB(h.x, d::kR7F, h.z) == "minecraft:piston_arm_collision" ? "minecraft:air" : w.getB(h.x, d::kR7F, h.z));
            if (out && w.t % 8 < 4) w.setB(b.x, d::kR7F, b.z, "minecraft:piston_arm_collision"); // shoves the observer out of its cell
        }
        auto const& r   = d::kR7Red;
        auto&       box = w.boxes[{d::kR7Disp.x, d::kR7Disp.y, d::kR7Disp.z}];
        if (w.getB(r.x, r.y, r.z) == "minecraft:redstone_block" && has(box.sig, "minecraft:trident")) {
            box.sig.clear();
            w.spawn("minecraft:thrown_trident", {d::kR7X + 0.5, static_cast<double>(d::kR7F), d::kR7Z + 0.5});
        }
    }
};

} // namespace

TEST_CASE("ifd sites: R7 tries the four piston and observer sets until the heads move, then fires and times a golem dry and wet") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    // Fake game: the piston numbers point the other way round (set 1), observers as documented (set 0).
    R7Rule rule{w};
    rule.learn(d::kR7Pistons[1]);
    rule.learn(d::kR7Obs[0]);
    w.onSim = [&] { rule.tick(1, 0); };

    cmd("r7_build");
    CHECK(w.seen("人不在场地旁边，先输 go_r7"));
    cmd("go_r7");
    CHECK(std::abs(w.pl.x - 3001.0) < 0.01 && std::abs(w.pl.z - 311.5) < 0.01);
    CHECK_EQ(w.getB(3001, 287, 311), "minecraft:air"); // not built yet: nothing under the stand
    cmd("r7_build");
    CHECK(w.seen("R7 搭好了"));
    CHECK_EQ(w.getB(3001, 287, 311), "minecraft:glass");
    CHECK_EQ(w.getB(d::kR7Disp.x, d::kR7Disp.y, d::kR7Disp.z), "minecraft:dispenser");
    CHECK_EQ(d::kR7Disp.y, d::kR7Ceil); // 12-05: the dispenser is one of the lid's four cells, the other three are glass
    for (auto const& h : d::kR7Heads) {
        auto lid = w.getB(h.x, d::kR7Ceil, h.z);
        CHECK(lid == "minecraft:glass" || (h.x == d::kR7Disp.x && h.z == d::kR7Disp.z && lid == "minecraft:dispenser"));
        for (int y = d::kR7F; y < d::kR7Ceil; ++y) CHECK_EQ(w.getB(h.x, y, h.z), "minecraft:air");
    }
    CHECK(d::kR7F + 2.9 <= d::kR7Ceil && d::kR7F + 1 + 2.9 > d::kR7Ceil); // a golem (2.9 tall) fits on the floor, not one block up
    CHECK_EQ(w.getB(d::kR7Chest.x, d::kR7Chest.y, d::kR7Chest.z), "minecraft:chest");
    for (auto const& h : d::kR7Hoppers) CHECK_EQ(w.getB(h.x, h.y, h.z), "minecraft:hopper");
    w.advance(20 * 30, [&] { return w.seen("可以 r7_fire 了") || w.seen("进去看看"); });
    CHECK(w.seen("活塞没动，换第 2 种朝向再看"));
    CHECK(w.seen("活塞没动，换第 3 种朝向再看"));
    CHECK(!w.seen("换第 4 种"));
    CHECK(w.seen("四个活塞都在动，一秒伸 "));
    CHECK(w.seen("活塞反过来才动"));
    CHECK(w.seen("活塞朝向读到是 西4、东5、北2、南3")); // set 1: each number turned round (west side pushes east as 5 in set 0)
    CHECK(w.seen("可以 r7_fire 了"));
    CHECK(!w.seen("伸得比半秒一下慢"));
    auto const& clock = w.streams["tests"].back();
    CHECK(clock.value("kind", "") == "r7_clock" && clock.value("result", "") == "moving");
    CHECK(clock.value("pistonFlip", false) && !clock.value("obsFlip", true));
    // The observers went off and back on with every try; the pistons were swapped only once.
    for (int i = 0; i < 4; ++i) CHECK(rule.sideWorks(i, 1, 0));

    cmd("r7_fire");
    CHECK(w.seen("发射器里放了一把普通三叉戟"));
    w.advance(80);
    CHECK(w.seen("三叉戟落到井里了，可以 r7_drop 了"));
    CHECK_EQ(w.count("minecraft:thrown_trident"), 1);
    CHECK_EQ(w.getB(d::kR7Red.x, d::kR7Red.y, d::kR7Red.z), "minecraft:air");

    // An enchanted trident put in by hand is used as it is, never replaced.
    w.boxes[{d::kR7Disp.x, d::kR7Disp.y, d::kR7Disp.z}].sig = "3:minecraft:trident:1;";
    auto k0 = w.log.size();
    cmd("r7_fire");
    CHECK(w.seen("用发射器里那把三叉戟", k0));
    w.advance(80);
    CHECK(w.seen("井里有 2 把三叉戟", k0));

    auto chest = std::make_tuple(d::kR7Chest.x, d::kR7Chest.y, d::kR7Chest.z);
    auto drop  = [&](int ticks, int iron, char const* expect) {
        auto from = w.log.size();
        cmd("r7_drop");
        CHECK(w.seen("先停活塞，1 秒后放铁傀儡", from));
        cmd("r7_drop");
        CHECK(w.seen("正在放，等一下", from));
        // 12-05: the clock stops, the golem goes onto the pit floor, the clock goes back on.
        w.advance(10);
        for (auto const& h : d::kR7Heads) CHECK(w.getB(h.x, d::kR7F, h.z) != "minecraft:piston_arm_collision");
        w.advance(30); // 1 s to stop, 1 s to stand: the timing starts with the clock back on
        CHECK(w.seen("放好了，活塞开了", from));
        CHECK(!w.seen("没站到井底", from));
        std::int64_t id = 0;
        for (auto const& [eid, e] : w.ents) {
            if (e.type == GOLEM) {
                id = eid;
                CHECK(std::abs(e.pos.y - d::kR7F) < 0.01);
            }
        }
        CHECK(id != 0);
        for (int i = 0; i < 4; ++i) CHECK(rule.sideWorks(i, 1, 0)); // observers back
        cmd("r7_drop");
        CHECK(w.seen("上一只还没死", from));
        w.advance(ticks - 1);
        w.boxes[chest].iron += iron; // the hoppers carried the drops down
        w.kill(id, "projectile");
        w.advance(1);
        cmd("r7_drop");
        CHECK(w.seen("上一只的铁还在数", from));
        w.advance(70);
        CHECK(w.seen(expect, from));
    };
    drop(130, 4, "R7 干的：6.5 秒死，铁锭 4");
    auto const& dry = w.streams["tests"].back();
    CHECK(dry.value("kind", "") == "r7" && !dry.value("wet", true) && dry.value("iron", 0) == 4);
    CHECK(dry.value("cause", "") == "projectile" && dry.value("pistonFlip", false));

    cmd("r7_wet");
    CHECK(w.seen("井底放水了"));
    for (auto const& h : d::kR7Heads) {
        auto b = w.getB(h.x, d::kR7F, h.z);
        CHECK(b == "minecraft:water" || b == "minecraft:piston_arm_collision"); // a head sticking out keeps its cell
    }
    drop(50, 3, "R7 泡水：2.5 秒死，铁锭 3");
    CHECK(w.streams["tests"].back().value("wet", false));

    k0 = w.log.size();
    cmd("r7_check");
    CHECK(w.seen("井里三叉戟 2 把，泡水", k0));
    w.advance(80);
    CHECK(w.seen("四个活塞都在动", k0));
    CHECK(!w.seen("可以 r7_fire 了", k0));

    w.onSim = {};
    cmd("r7_dry");
    w.advance(20);
    for (auto const& h : d::kR7Heads) CHECK(w.getB(h.x, d::kR7F, h.z) != "minecraft:water");
    cmd("r7_clear");
    CHECK(w.seen("R7 拆掉了"));
    CHECK_EQ(w.count("minecraft:thrown_trident"), 0);
    CHECK_EQ(w.getB(d::kR7Disp.x, d::kR7Disp.y, d::kR7Disp.z), "minecraft:air");
    for (auto const& l : w.log) CHECK(!has(l, "出错了") && !has(l, "指令失败"));
    for (auto const& c : w.unknown) std::printf("    unknown command: %s\n", c.c_str());
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd sites: R7 tells pistons pushing outward from moving ones, and says when a golem is held up off the pit floor") {
    FakeWorld w;
    Sites     s(w);
    w.sites = &s;
    // Fake game: set 0 pushes the heads out behind the pistons, set 1 into the pit (the 12-05 trial could not tell these apart).
    R7Rule rule{w};
    rule.learn(d::kR7Pistons[1]);
    rule.learn(d::kR7Obs[0]);
    rule.outwardPistons = 0;
    w.onSim             = [&] { rule.tick(1, 0); };
    s.command("go_r7", w.pl);
    s.command("r7_build", w.pl);
    w.advance(20 * 30, [&] { return w.seen("可以 r7_fire 了") || w.seen("进去看看"); });
    CHECK(w.seen("西、东、北、南的活塞往外推，换第 2 种朝向再看"));
    CHECK(w.seen("活塞反过来才动"));
    std::vector<std::string> results;
    for (auto const& r : w.streams["tests"]) results.push_back(r.value("result", ""));
    CHECK(!results.empty() && results.front() == "outward" && results.back() == "moving");
    CHECK(w.streams["tests"].front()["outward"][0].get<int>() > 0);
    // A golem held up a block over the floor (what happened in the trial) is said once and recorded.
    s.command("r7_drop", w.pl);
    w.advance(45, [&] { return w.seen("放好了"); });
    for (auto& [id, e] : w.ents) {
        if (e.type == GOLEM) e.pos.y = d::kR7F + 1;
    }
    w.advance(40);
    CHECK(w.seen("铁傀儡被托高了，脚在 y=284.00"));
    CHECK(w.streams["tests"].back().value("kind", "") == "r7_raised");
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd sites: R7 names the sides that stay still, and goes back to the documented set when nothing ever moves") {
    {
        FakeWorld w;
        Sites     s(w);
        w.sites = &s;
        R7Rule rule{w};
        rule.learn(d::kR7Pistons[0]);
        rule.learn(d::kR7Obs[0]);
        rule.sides = {0, 1, 3}; // the north piston never moves
        w.onSim    = [&] { rule.tick(0, 0); };
        s.command("go_r7", w.pl);
        s.command("r7_build", w.pl);
        w.advance(20 * 10);
        CHECK(w.seen("北的活塞没动，输 r7_kick"));
        CHECK(!w.seen("换第 2 种")); // some moved: the numbers are right, no other set is tried
        CHECK(w.streams["tests"].back().value("result", "") == "partly");
    }
    {
        FakeWorld w;
        Sites     s(w);
        w.sites = &s;
        R7Rule rule{w};
        rule.learn(d::kR7Pistons[0]);
        rule.learn(d::kR7Obs[0]);
        s.command("go_r7", w.pl);
        s.command("r7_build", w.pl); // no onSim: nothing ever moves
        w.advance(20 * 20);
        CHECK(w.seen("换第 4 种朝向再看"));
        CHECK(w.seen("四种朝向都没读到活塞在动，换回第一种了，进去看看"));
        for (int i = 0; i < 4; ++i) CHECK(rule.sideWorks(i, 0, 0)); // back on the documented set
        CHECK(w.streams["tests"].back().value("result", "") == "none");
        s.command("r7_check", w.pl);
        w.advance(80);
        CHECK(w.seen("井里三叉戟 0 把，干的"));
        CHECK(w.seen("活塞没动，输 r7_kick"));
        s.command("r7_fire", w.pl);
        w.advance(80); // the fake dispenser never fires without the rule
        CHECK(w.seen("发射器没射出去"));
        CHECK(w.unknown.empty());
    }
}

TEST_CASE("ifd stats: the short chat line keeps the segment marker, the numbers and the notes") {
    vv::ifd::Result r;
    r.label   = "T5｜村民 10｜平台 15×15 不带水｜一刷出来就清掉";
    r.size    = 15;
    r.wet     = false;
    r.sec     = 1012;
    r.spawned = 25;
    CHECK_EQ(vv::ifd::tLineShort(r), std::string("T5 15×15 不带水：16 分 52 秒 25 只，每小时 89"));
    r = {};
    r.label   = "T6｜村民 30｜平台 19×19 带水（你那座）｜水推到营火上烧";
    r.sec     = 600;
    r.spawned = 18;
    r.paused  = 120;
    r.note    = "营火 3 分钟一只没烧死，这一段作废；中途停了";
    CHECK_EQ(vv::ifd::tLineShort(r), std::string("T6 30 个村民：10 分 0 秒 18 只，每小时 108，暂停了 2 分 0 秒，作废，中途停了"));
    CHECK_EQ(vv::ifd::tHead("T7｜村民 10｜平台 19×19 带水（你那座）｜一刷出来就清掉｜拆了中心床", 19, true), std::string("T7 拆了中心床"));
    CHECK_EQ(vv::ifd::tHead("村民 30｜平台 19×19 带水（你那座）｜水推进岩浆", 19, true), std::string("30 个村民"));
    CHECK_EQ(vv::ifd::tHead("村民 20｜平台 13×13 不带水｜水推到营火上烧", 13, false), std::string("20 个村民，13×13 不带水，营火"));
    r = {};
    r.label = "村民 30｜平台 19×19 带水（你那座）｜水推进岩浆";
    CHECK_EQ(vv::ifd::tLineShort(r), std::string("30 个村民：0 秒 0 只"));
    // 12-05: golems that really die: the average spawn-to-death time follows the rate (T0-b compares it at 1x and 20x).
    r.sec     = 1027;
    r.spawned = 25;
    r.kill    = 18.9;
    CHECK_EQ(vv::ifd::tLineShort(r), std::string("30 个村民：17 分 7 秒 25 只，每小时 88，出生到死 18.9 秒"));
}

// ---------- T9: which blocks also stop the 8 cells around them (12-04) ----------

namespace {

std::vector<vv::ifd::BlockSpot> t9Spots() {
    std::vector<vv::ifd::BlockSpot> out;
    for (auto const& b : d::kT9Spots) out.push_back({b.kind, b.x - TX, b.z - TZ});
    return out;
}

vv::ifd::BlockStats t9Stats(std::map<std::pair<int, int>, int> const& cols) {
    auto spots = t9Spots();
    return vv::ifd::blockStats(cols, spots, d::kT9Names, d::kT9Blank);
}

} // namespace

TEST_CASE("ifd data: T9 lays six blocks, glass and a blank, 3 spots each, whose 3x3s keep clear of each other and of the hole") {
    FakeWorld w;
    for (auto c : d::kTBuild) w.run(std::string(c));
    for (auto c : d::kT9Build) w.run(std::string(c));
    char const* want[] = {"minecraft:glowstone", "minecraft:polished_andesite_slab", "minecraft:trapdoor", "minecraft:torch",
                          "minecraft:stone_button", "minecraft:white_carpet", "minecraft:glass", "minecraft:air"};
    static_assert(std::size(want) == std::size(d::kT9Names));
    int                                per[std::size(want)]{};
    std::map<std::pair<int, int>, int> owner; // cell of a 3x3 -> its spot
    for (int i = 0; i < static_cast<int>(std::size(d::kT9Spots)); ++i) {
        auto const& b = d::kT9Spots[i];
        ++per[b.kind];
        CHECK_EQ(w.getB(b.x, P + 1, b.z), std::string(want[b.kind]));
        for (int a = -1; a <= 1; ++a) {
            for (int c = -1; c <= 1; ++c) {
                int x = b.x + a, z = b.z + c, ring = std::max(std::abs(x - TX), std::abs(z - TZ));
                CHECK(!owner.contains({x, z})); // no cell around two spots
                owner[{x, z}] = i;
                CHECK(ring >= 2 && ring <= 8);   // in the 17x17, off the hole
                CHECK_EQ(w.getB(x, P, z), std::string("minecraft:stone_bricks"));
                if (a || c) CHECK_EQ(w.getB(x, P + 1, z), std::string("minecraft:air")); // the 8 around: bare platform
                CHECK_EQ(w.getB(x, P + 2, z), std::string("minecraft:air"));
            }
        }
    }
    for (int n : per) CHECK_EQ(n, 3);
    // Open ground: the outer ring of the 17x17 and the three blank spots.
    auto st = t9Stats({});
    CHECK_EQ(st.openCells, 64 + 27);
    // Laying the clean dry platform takes every block away.
    for (auto c : d::kPlat[0]) w.run(std::string(c));
    for (auto const& b : d::kT9Spots) CHECK_EQ(w.getB(b.x, P + 1, b.z), std::string("minecraft:air"));
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd stats: T9 counts each kind's own cells and the 8 around, against the open ground's golems per cell") {
    std::map<std::pair<int, int>, int> cols;
    auto                               spots = t9Spots();
    // Two golems on every open cell (91 cells), none next to any real block.
    for (int dx = -8; dx <= 8; ++dx) {
        for (int dz = -8; dz <= 8; ++dz) {
            if (std::max(std::abs(dx), std::abs(dz)) <= 1) continue;
            bool open = std::all_of(spots.begin(), spots.end(), [&](auto const& b) {
                return b.kind == d::kT9Blank || std::max(std::abs(dx - b.dx), std::abs(dz - b.dz)) >= 2;
            });
            if (open) cols[{dx, dz}] = 2;
        }
    }
    // The torch (kind 3): one on its own cell at (6, 6), and 5 west of the one at (0, 3).
    cols[{6, 6}] += 1;
    cols[{-1, 3}] += 5;
    // Outside the count: the hole and beyond the 17x17.
    cols[{0, 0}] += 7;
    cols[{9, 0}] += 4;
    auto st = t9Stats(cols);
    CHECK_EQ(st.openCells, 91);
    CHECK_EQ(st.openGolems, 182);
    CHECK_EQ(st.total, 182 + 6);
    CHECK(std::abs(st.perCell - 2.0) < 1e-9);
    CHECK_EQ(st.rows.size(), 8u);
    auto const& torch = st.rows[3];
    CHECK_EQ(torch.name, std::string("火把"));
    CHECK_EQ(torch.spots, 3);
    CHECK_EQ(torch.self, 1);
    CHECK_EQ(torch.near, 5);
    CHECK_EQ(torch.grid[3], 5); // west of the spot, middle row
    CHECK(std::abs(torch.selfExp - 6.0) < 1e-9 && std::abs(torch.nearExp - 48.0) < 1e-9);
    CHECK_EQ(st.rows[0].self + st.rows[0].near, 0); // glowstone: nothing there
    CHECK_EQ(st.rows[d::kT9Blank].self, 6);         // the blank's own cells are open ground
    CHECK_EQ(st.rows[d::kT9Blank].near, 48);
    CHECK(st.enough); // 2 per cell x 3 spots = 6 expected on each kind's own cells, 5 needed
    auto lines = vv::ifd::blockLines(st, 1);
    CHECK_EQ(lines.size(), 11u);
    CHECK_EQ(lines[0], std::string("T9 方块：一共 188 只，每种是 3 处加起来"));
    CHECK_EQ(lines[4], std::string("火把：自己那格 1 只，周围 8 格 5 只，平均该有 6 和 48"));
    CHECK_EQ(lines[9], std::string("空地 91 格刷了 182 只，每格 2 只"));
    CHECK_EQ(lines[10], std::string("样本够了"));
    auto j = vv::ifd::toJson(st);
    CHECK(j["rows"][3]["near"] == 5 && j["rows"][3]["grid"][3] == 5 && j["openCells"] == 91 && j["enough"] == true);

    // Too few: 45 golems on open ground of 91 cells, 90 in all. 5 x 91 / 3 = 151.7 -> 152 needed on open ground, 107 short,
    // at 2 golems in all for each one on open ground: about 214 more.
    std::map<std::pair<int, int>, int> few;
    few[{8, 8}]   = 45;
    few[{-6, -5}] = 45; // next to the glowstone at (-6, -6)
    st            = t9Stats(few);
    CHECK_EQ(st.total, 90);
    CHECK(!st.enough);
    CHECK_EQ(st.more, 214);
    CHECK_EQ(st.rows[0].near, 45);
    CHECK_EQ(vv::ifd::blockLines(st, 2).front(), std::string("T9 方块：2 段一共 90 只，每种是 3 处加起来"));
    CHECK_EQ(vv::ifd::blockLines(st, 2).back(), std::string("样本还不够，大约还要刷 214 只"));
    // Nothing yet: the guess goes by the 17x17's 280 cells against the 91 open ones.
    st = t9Stats({});
    CHECK(!st.enough);
    CHECK_EQ(st.more, 468); // 152 x 280 / 91 = 467.7
}

TEST_CASE("ifd sites: T9 lays the blocks, counts by column, adds the T9 segments up and replays its gold map with the blocks") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    auto put = [&](int dx, int dz, int n, double y = P + 1.0) {
        for (int i = 0; i < n; ++i) w.spawn(GOLEM, {TX + dx + 0.5, y, TZ + dz + 0.5});
        w.advance(1);
    };
    cmd("go_t");
    cmd("t_build"); // no villagers: the fake world spawns nothing by itself
    auto k0 = w.log.size();
    cmd("t_blocks");
    CHECK(w.seen("方块摆好了，先输 t_instant，再 t_start", k0));
    CHECK_EQ(w.getB(TX - 6, P + 1, TZ - 6), std::string("minecraft:glowstone"));
    CHECK_EQ(w.getB(TX - 9, P + 1, TZ), std::string("minecraft:air")); // the water is gone
    cmd("t_start");
    CHECK(w.seen("这段要一刷出来就清掉，先输 t_instant", k0));
    cmd("t_instant");
    cmd("t_start");
    CHECK(w.seen("开始计时：0 个村民，摆了方块，刷出来就清掉", k0));

    put(-6, -6, 1, P + 2.0); // on top of the glowstone at (-6, -6)
    put(3, 1, 2);            // next to the glowstone at (3, 0)
    put(8, 8, 3);            // open ground
    CHECK_EQ(w.count(GOLEM), 0); // cleared as they spawn
    CHECK_EQ(w.getB(TX + 8, P, TZ + 8), std::string("minecraft:gold_block"));
    k0 = w.log.size();
    cmd("t_show");
    CHECK(w.seen("T9 方块：0 秒 6 只", k0) && w.seen("还在计时", k0)); // the segment line
    CHECK(w.seen("T9 方块：一共 6 只，每种是 3 处加起来", k0));
    CHECK(w.seen("荧石：自己那格 1 只，周围 8 格 2 只", k0));
    CHECK(w.seen("空地 91 格刷了 3 只", k0));
    CHECK(w.seen("样本还不够", k0));
    cmd("t_stop");
    auto const& rows = w.streams["tests"];
    CHECK_EQ(rows.size(), 2u); // the segment row, then the T9 row
    CHECK(!rows[0].contains("kind") && rows[0].value("blocks", false) && rows[0]["label"].get<std::string>().starts_with("T9｜"));
    CHECK(rows[1].value("kind", "") == "t9" && rows[1]["segments"] == 1 && rows[1]["total"] == 6);
    CHECK(rows[1]["rows"][0]["self"] == 1 && rows[1]["rows"][0]["near"] == 2 && rows[1]["rows"][0]["name"] == "荧石");

    // A second segment adds up with the first; enough is said once.
    k0 = w.log.size();
    cmd("t_start");
    for (int dx = -8; dx <= 8; ++dx) put(dx, -8, 10); // the north row: 17 open cells, 170 golems
    CHECK(w.seen("T9 样本够了，可以 t_stop 了", k0));
    CHECK_EQ(std::count_if(w.log.begin() + static_cast<std::ptrdiff_t>(k0), w.log.end(), [](auto const& l) { return has(l, "样本够了"); }), 1);
    k0 = w.log.size();
    cmd("t_show");
    CHECK(w.seen("T9 方块：2 段一共 176 只", k0));
    CHECK(w.seen("样本够了", k0));

    // Laying another platform stops the T9 segment and takes the blocks away.
    k0 = w.log.size();
    cmd("t_p19");
    CHECK(w.seen("方块拆了", k0));
    CHECK_EQ(w.getB(TX - 6, P + 1, TZ - 6), std::string("minecraft:air"));
    CHECK(w.streams["tests"].back().value("kind", "") == "t9" && w.streams["tests"].back()["segments"] == 2);
    cmd("t_start"); // a plain segment now, not T9
    k0 = w.log.size();
    cmd("t_stop");
    CHECK(!w.seen("T9", k0));

    // The results come back after leaving the world; the gold map lays the blocks again.
    Sites again(w);
    w.sites = &again;
    k0      = w.log.size();
    again.command("t_show", w.pl);
    CHECK(w.seen("T9 方块：2 段一共 176 只", k0));
    again.command("go_t_top", w.pl);
    bool glow = false;
    again.command("t_maps", w.pl);
    w.advance(20 * 60, [&] {
        glow = glow || w.getB(TX - 6, P + 1, TZ - 6) == "minecraft:glowstone";
        return w.seen("金块图放完了", k0);
    });
    CHECK(glow);
    CHECK(w.seen("金块图放完了", k0));
    CHECK_EQ(w.getB(TX - 6, P + 1, TZ - 6), std::string("minecraft:air"));
    for (auto const& l : w.log) CHECK(!has(l, "不认识的指令") && !has(l, "全失败了"));
    CHECK(w.unknown.empty());
}

// ---------- 12-05: help, long auto runs, soul campfire by hand ----------

TEST_CASE("ifd sites: help lists every site in nine lines, R4, T8, the small village and T14 included") {
    FakeWorld w;
    Sites     s(w);
    w.sites = &s;
    s.command("help", w.pl);
    CHECK_EQ(w.log.size(), 9u);
    std::string all;
    for (auto const& l : w.log) all += l + "\n";
    // Every /ifd name is in the help, except the t_p sizes (listed) and go_t_top's prefix twins.
    for (auto const& n : Sites::names()) {
        if (n == "help") continue;
        if (!has(all, n)) std::printf("    not in help: %s\n", n.c_str());
        CHECK(has(all, n));
    }
}

TEST_CASE("ifd sites: t_long makes every auto run segment 100 golems or 80 minutes, kept after leaving the world") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_t");
    cmd("t_build");
    cmd("t_v30");
    w.advance(20 * 200, [&] { return w.seen("30 个村民放完了"); });
    cmd("t_work");
    w.advance(20 * 60 * 30, [&] { return w.seen("刷出第一只了"); });

    auto k0 = w.log.size();
    cmd("t_long");
    CHECK(w.seen("自动跑改成每段 100 只或 80 分钟", k0));
    CHECK(w.store["ifd"].value("long", false));
    {
        Sites again(w); // leaving and coming back: still long
        w.sites = &again;
        k0      = w.log.size();
        again.command("t_show", w.pl);
        CHECK(w.seen("自动跑现在每段 100 只或 80 分钟", k0));
        w.sites = &s;
    }

    k0 = w.log.size();
    cmd("t_auto_a");
    CHECK(w.seen("一共 7 段，每段 100 只或 80 分钟", k0));
    k0 = w.log.size();
    cmd("t_long"); // not while running
    CHECK(w.seen("正在自动跑，先输 t_auto_stop", k0));
    w.advance(20L * 60 * 90, [&] { return w.seen("第 2/7 段开始"); });
    CHECK(w.seen("第 2/7 段开始"));
    auto first = vv::ifd::resultFromJson(w.store["results"].back());
    CHECK(first.label.starts_with("T4｜村民 30"));
    CHECK(first.spawned == 100 || first.sec >= 80 * 60);
    CHECK(first.spawned > 25);
    cmd("t_auto_stop");

    k0 = w.log.size();
    cmd("t_long");
    CHECK(w.seen("自动跑改回每段 25 只或 20 分钟", k0));
    CHECK(!w.store["ifd"].value("long", true));
    w.pl = {100.5, 64, -20.5};
    cmd("go_r2"); // the remembered way back sits in the same file and keeps the setting
    CHECK(w.store["ifd"].contains("back") && !w.store["ifd"].value("long", true));
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd sites: t_soul lays a lit soul campfire in the hole by hand; a manual segment names it") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_t");
    cmd("t_build");
    cmd("t_soul");
    CHECK(w.seen("洞底换成灵魂营火了"));
    for (int dx = -1; dx <= 1; ++dx)
        for (int dz = -1; dz <= 1; ++dz) {
            CHECK_EQ(w.getB(TX + dx, P - 2, TZ + dz), "minecraft:soul_campfire");
            CHECK_EQ(w.getB(TX + dx, P - 1, TZ + dz), "minecraft:air");
        }
    auto k0 = w.log.size();
    cmd("t_start");
    CHECK(w.seen("开始计时：0 个村民，19×19 带水，灵魂营火", k0));
    cmd("t_stop");
    CHECK(w.seen("0 个村民，灵魂营火：0 秒 0 只", k0));
    cmd("t_lava");
    CHECK_EQ(w.getB(TX, P - 1, TZ), "minecraft:lava");
    CHECK_EQ(w.getB(TX, P - 2, TZ), "minecraft:polished_andesite_slab");
    CHECK(w.unknown.empty());
}

// ---------- T10: how far away another village stays apart (12-05) ----------

namespace {

// T10's fake rule (not the game's): every bed of the test village is held by one of its villagers, in pod order; an outpost
// villager that has stood 100 ticks holds its bed and brewing stand; an outpost bed 96 or fewer blocks east of the centre bed
// joins the test village (its box stretches to the bed), farther ones make a village of their own around the bed.
struct T10Rule {
    FakeWorld&                            w;
    std::map<std::int64_t, std::uint64_t> born;

    std::vector<vv::VillageSnapshot> operator()() {
        vv::VillageSnapshot test;
        test.id     = "test";
        test.bounds = w.villageBox;
        std::vector<std::int64_t> pods;
        for (auto const& [id, e] : w.ents) {
            if (e.type == VILLAGER && FakeWorld::inVillage(e.pos)) pods.push_back(id);
        }
        std::size_t k = 0;
        for (auto const& [key, type] : w.blocks) {
            auto [x, y, z] = key;
            if (type != "minecraft:bed" || y != d::kBedY || std::abs(x - TX) > 16) continue;
            vv::PoiInfo p;
            p.pos  = {x, y, z};
            p.kind = 0;
            if (k < pods.size()) p.ownerId = pods[k++];
            test.pois.push_back(p);
        }
        for (auto id : pods) {
            vv::VillagerInfo v;
            v.id   = id;
            v.role = 0;
            test.villagers.push_back(v);
        }
        std::vector<vv::VillageSnapshot> out;
        for (std::size_t i = 0; i < std::size(d::kT10Dists); ++i) {
            auto const& pod = d::kT10Pods[i];
            for (auto const& [id, e] : w.ents) {
                if (e.type != VILLAGER || std::abs(e.pos.x - (pod.x + 0.5)) > 0.6 || std::abs(e.pos.z - (pod.z + 0.5)) > 0.6) continue;
                born.try_emplace(id, w.t);
                if (w.t - born[id] < 100) continue;
                auto const& b = d::kT10Beds[i];
                auto const& j = d::kT10Jobs[i];
                vv::PoiInfo bed, job;
                bed.pos     = {b.x, b.y, b.z};
                bed.kind    = 0;
                bed.ownerId = id;
                job.pos     = {j.x, j.y, j.z};
                job.kind    = 2;
                job.ownerId = id;
                vv::VillagerInfo v;
                v.id   = id;
                v.role = 0;
                if (d::kT10Dists[i] <= 96) {
                    test.bounds.max.x = b.x + 1;
                    test.pois.push_back(bed);
                    test.pois.push_back(job);
                    test.villagers.push_back(v);
                } else {
                    vv::VillageSnapshot o;
                    o.id     = "outpost";
                    o.bounds = {
                        {b.x - 32.0, b.y - 12.0, b.z - 32.0},
                        {b.x + 32.0, b.y + 12.0, b.z + 32.0}
                    };
                    o.pois      = {bed, job};
                    o.villagers = {v};
                    out.push_back(o);
                }
            }
        }
        out.insert(out.begin(), test);
        return out;
    }
};

} // namespace

TEST_CASE("ifd sites: T10 puts an outpost east of the test village, reads the villages once it settles, and again after a clear") {
    FakeWorld w;
    Sites     s(w);
    w.sites = &s;
    T10Rule rule{w, {}};
    w.villagesRule = [&rule] { return rule(); };
    auto cmd       = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_t");
    cmd("t_build");
    cmd("t_v30");
    w.advance(20 * 200, [&] { return w.seen("30 个村民放完了"); });
    cmd("t_v10");

    auto home = w.pl;
    w.pl      = {100.5, 64, -20.5};
    cmd("t10_88");
    CHECK(w.seen("人不在场地旁边，先输 go_t10"));
    w.pl = home;
    cmd("go_t10");
    CHECK(w.seen("到 T10 了，等 3 秒再输 t10_88"));
    CHECK(std::abs(w.pl.x - 3045.5) < 0.01 && std::abs(w.pl.z - -160.5) < 0.01);
    auto k0 = w.log.size();
    cmd("t10_88");
    CHECK(w.seen("测试村现在 10 个村民，先输 t_v30", k0));
    CHECK_EQ(w.getB(3088, d::kBedY, TZ), "minecraft:air"); // nothing placed
    cmd("go_t");
    cmd("t_v30");
    CHECK(w.seen("现在 10 个，补到 30 个，5 秒放一个", k0));
    w.advance(20 * 200, [&] { return w.seen("30 个村民放完了", k0); });
    cmd("go_t10");

    // 88: joins in the fake rule.
    k0 = w.log.size();
    cmd("t10_88");
    CHECK(w.seen("前哨放在 88 格了，认上床再报", k0));
    CHECK_EQ(w.getB(3088, d::kBedY, TZ), "minecraft:bed");
    CHECK_EQ(w.getB(3086, d::kPodY, TZ - 1), "minecraft:brewing_stand");
    CHECK_EQ(w.getB(3086, d::kPodY, TZ), "minecraft:air");
    CHECK_EQ(w.getB(3085, d::kPodY, TZ), "minecraft:glass");
    CHECK_EQ(w.entities(VILLAGER, {3086.5, static_cast<double>(d::kPodY), TZ + 0.5}, 1.2).size(), 1u);
    cmd("t10_96");
    CHECK(w.seen("前哨还在 88 格，先输 t10_clear", k0));
    w.advance(20 * 30, [&] { return w.seen("前哨 88 格，放下", k0); });
    auto said = w.startingWith({"前哨", "测试村", "放前哨", "和放前哨", "另一个村"}, k0);
    dump(said);
    CHECK(w.seen("这一带 1 个村庄", k0));
    CHECK(w.seen("测试村盒子 x 2968～3089、y 270～294、z -192～-128，中心 (3028, 282, -160)", k0));
    CHECK(w.seen("放前哨之前盒子 x 2968～3032、y 270～294、z -192～-128，中心 (3000, 282, -160)", k0));
    CHECK(w.seen("前哨的床有人认了，算在测试村", k0));
    CHECK(w.seen("前哨的酿造台有人认了，算在测试村", k0));
    CHECK(w.seen("前哨村民认的是前哨那张床", k0));
    CHECK(w.seen("前哨村民算在测试村的村民里", k0));
    auto const& rows = w.streams["tests"];
    CHECK(!rows.empty() && rows.back().value("kind", "") == "t10" && rows.back().value("phase", "") == "placed");
    CHECK(!rows.empty() && rows.back()["dist"] == 88 && rows.back()["bed"]["in"] == "test" && rows.back()["villages"].size() == 1u);

    // A clear is read 60 seconds later; nothing new goes down before that.
    k0 = w.log.size();
    cmd("t10_clear");
    CHECK(w.seen("前哨拆了，60 秒后读一次", k0));
    CHECK_EQ(w.getB(3088, d::kBedY, TZ), "minecraft:air");
    CHECK_EQ(w.count(VILLAGER), 30);
    cmd("t10_104");
    CHECK(w.seen("前哨刚拆，读完再放", k0));
    w.advance(20 * 61);
    CHECK(w.seen("前哨拆了 60 秒，这一带 1 个村庄", k0));
    CHECK(w.seen("测试村盒子 x 2968～3032、y 270～294、z -192～-128，中心 (3000, 282, -160)", k0));
    CHECK(w.seen("和放前哨之前一样", k0));
    CHECK(rows.back().value("phase", "") == "cleared");

    // 104: a village of its own in the fake rule.
    k0 = w.log.size();
    cmd("t10_104");
    w.advance(20 * 30, [&] { return w.seen("前哨 104 格，放下", k0); });
    CHECK(w.seen("这一带 2 个村庄", k0));
    CHECK(w.seen("和放前哨之前一样", k0));
    CHECK(w.seen("另一个村盒子 x 3072～3136、y 270～294、z -192～-128，中心 (3104, 282, -160)", k0));
    CHECK(w.seen("前哨的床有人认了，算在另一个村", k0));
    CHECK(w.seen("前哨村民算在另一个村的村民里", k0));
    CHECK(rows.back()["bed"]["in"] == "other" && rows.back()["villages"].size() == 2u);
    k0 = w.log.size();
    cmd("t10_read");
    CHECK(w.seen("前哨 104 格，放下", k0) && w.seen("这一带 2 个村庄", k0));
    CHECK(rows.back().value("phase", "") == "read");

    // Not settled in two minutes: read anyway (here the villager is gone).
    cmd("t10_clear");
    w.advance(20 * 61);
    k0 = w.log.size();
    cmd("t10_100");
    w.run("kill @e[type=villager_v2,x=3098,y=283,z=-160,dx=0,dy=1,dz=0]");
    w.advance(20 * 125, [&] { return w.seen("前哨 100 格，放下", k0); });
    CHECK(w.seen("前哨 100 格，放下 12", k0)); // 120 s, the line says the seconds
    CHECK(w.seen("前哨的床没进哪个村", k0));
    CHECK(w.seen("前哨村民不见了", k0));
    cmd("t10_clear");
    for (int dist : d::kT10Dists) CHECK_EQ(w.getB(3000 + dist, d::kBedY, TZ), "minecraft:air");
    for (auto const& l : w.log) CHECK(!has(l, "出错了") && !has(l, "不认识的指令") && !has(l, "全失败了"));
    CHECK(w.unknown.empty());
}

// ---------- 12-05: the small village (T12 platform height, T13 floor material) ----------

namespace {

int const HX = d::kHX, HZ = d::kHZ, HY = d::kHBedY;

// Fake rule for the small village, like simTick: with 10 villagers and 20 beds there and the player near, a golem spawns
// 1 tick in 700 on the topmost block of a random column of the 17x17, feet at most 6 blocks above or below the bed; glass
// is not stood on (the iron farm episode's #9), the bed neither (#28), a bottom slab puts the feet half a block down.
// Not the game's rule: only the flow is tested.
void smallSim(FakeWorld& w) {
    if (w.rand() >= 1.0 / 700) return;
    if (std::abs(w.pl.z - HZ) > 60) return;
    int vill = static_cast<int>(w.entities(VILLAGER, {HX + 15.0, HY + 1.0, HZ + 0.0}, 12).size());
    int beds = 0;
    for (auto const& [k, v] : w.blocks) {
        auto [x, y, z] = k;
        beds += v == "minecraft:bed" && y == HY && std::abs(z - HZ) < 12 && x >= HX - 1 && x < HX + 25 ? 1 : 0;
    }
    if (vill < 10 || beds < 20) return;
    int x = HX + static_cast<int>(std::floor(w.rand() * 17)) - 8;
    int z = HZ + static_cast<int>(std::floor(w.rand() * 17)) - 8;
    for (int y = HY + 5; y >= HY - 7; --y) {
        auto b = w.getB(x, y, z);
        if (b == "minecraft:air") continue;
        if (b == "minecraft:glass" || b == "minecraft:bed") return;
        double feet = y + 1;
        if (b == "minecraft:stone_brick_slab" && has(w.states[{x, y, z}], "bottom")) feet = y + 0.5;
        w.spawn(GOLEM, {x + 0.5, feet, z + 0.5});
        return;
    }
}

// The game's village as /vv probe would read it: the initial box around the centre bed, 20 bed POIs, one claimed per villager.
std::vector<vv::VillageSnapshot> smallVillage(FakeWorld const& w) {
    auto in = w.entities(VILLAGER, {HX + 15.0, HY + 1.0, HZ + 0.0}, 12);
    if (in.empty()) return {};
    vv::VillageSnapshot v;
    v.bounds = {
        {HX - 32.0, HY - 12.0, HZ - 32.0},
        {HX + 32.0, HY + 12.0, HZ + 32.0}
    };
    int i = 0;
    for (auto const& b : d::kHBeds) {
        if (w.getB(b.x, HY, b.z) != "minecraft:bed") continue;
        vv::PoiInfo p;
        p.pos  = {b.x, HY, b.z};
        p.kind = 0;
        if (i < static_cast<int>(in.size())) p.ownerId = in[i].id;
        ++i;
        v.pois.push_back(p);
    }
    for (auto const& e : in) v.villagers.push_back({e.id, 0});
    return {v};
}

} // namespace

TEST_CASE("ifd data: the small village keeps beds and pods 10+ blocks off the centre bed; seven layers of 277 cells; six floors of 35") {
    CHECK_EQ(std::size(d::kHPods), 10u);
    CHECK_EQ(std::size(d::kHBeds), 20u);
    CHECK(d::kHBeds[0].x == HX && d::kHBeds[0].z == HZ);
    for (std::size_t i = 1; i < std::size(d::kHBeds); ++i) CHECK(d::kHBeds[i].x >= HX + 10);
    for (auto const& p : d::kHPods) CHECK(p.x >= HX + 10 && std::max(std::abs(p.x - HX), std::abs(p.z - HZ)) <= 32);
    CHECK(std::max(std::abs(d::kHPods[0].x - HX), std::abs(d::kHPods[0].z - HZ)) <= 16); // the first villager sees the centre bed
    FakeWorld w;
    for (auto c : d::kHBuild) w.run(std::string(c));
    CHECK_EQ(w.getB(HX, HY, HZ), "minecraft:bed");
    auto count = [&](int y, char const* type) {
        int n = 0;
        for (int dx = -8; dx <= 8; ++dx)
            for (int dz = -8; dz <= 8; ++dz) n += w.getB(HX + dx, y, HZ + dz) == type ? 1 : 0;
        return n;
    };
    for (std::size_t i = 0; i < std::size(d::kHFeet); ++i) {
        for (auto c : d::kHLevel[i]) w.run(std::string(c));
        CHECK_EQ(d::kHPlatY[i] + 1 - HY, d::kHFeet[i]);
        CHECK_EQ(count(d::kHPlatY[i], "minecraft:stone_bricks"), 277);
        int others = 0;
        for (auto y : d::kHPlatY) others += y == d::kHPlatY[i] ? 0 : count(y, "minecraft:stone_bricks");
        CHECK_EQ(others, 0);
        CHECK_EQ(w.getB(HX, HY, HZ), "minecraft:bed"); // the centre bed is never touched
    }
    for (auto c : d::kHFloor) w.run(std::string(c));
    CHECK_EQ(count(d::kHFloorY, "minecraft:stone_brick_slab"), 70);
    CHECK_EQ(count(d::kHFloorY, "minecraft:glowstone"), 35);
    CHECK_EQ(count(d::kHFloorY, "minecraft:sea_lantern"), 35);
    CHECK_EQ(count(d::kHFloorY, "minecraft:glass"), 35);
    CHECK_EQ(count(d::kHFloorY, "minecraft:stone_bricks"), 35);
    CHECK_EQ(count(d::kHPlatY[6], "minecraft:stone_bricks"), 0); // the last T12 layer went
    CHECK(has(w.states[{d::kHPatches[0].x1, d::kHFloorY, d::kHPatches[0].z1}], "\"top\""));
    CHECK(has(w.states[{d::kHPatches[1].x1, d::kHFloorY, d::kHPatches[1].z1}], "\"bottom\""));
    CHECK_EQ(std::string(d::kHFloorNames[d::kHFloorRef]), "石砖");
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd stats: T13 compares each floor's golems per cell with the stone bricks' and says when the sample is enough") {
    std::vector<vv::ifd::FloorPatch> patches{
        {0, -8, -8, -2, -4},
        {1,  2, -8,  8, -4},
        {2, -8,  4, -2,  8}
    };
    std::string_view const           names[] = {"上半砖", "玻璃", "石砖"};
    std::map<std::pair<int, int>, int> cols{
        {{-8, -8}, 20}, // 上半砖 40 in all
        {{-2, -4}, 20},
        {{-8, 4},  25}, // 石砖 30 in all
        {{-2, 8},  5 },
        {{0, 0},   2 }, // between the patches
    };
    auto st = vv::ifd::floorStats(cols, patches, names, 2);
    CHECK_EQ(st.total, 70);
    CHECK_EQ(st.outside, 2);
    CHECK_EQ(st.rows[0].cells, 35);
    CHECK_EQ(st.rows[0].golems, 40);
    CHECK_EQ(st.rows[1].golems, 0);
    CHECK_EQ(st.rows[2].golems, 30);
    CHECK(std::abs(st.rows[1].expected - 30) < 1e-9); // glass at the stone bricks' rate
    CHECK(!st.enough);                                  // 30 < 40 on the stone bricks
    CHECK_EQ(st.more, 24);                              // 10 more on the stone bricks, 72 / 30 golems in all per one there
    auto lines = vv::ifd::floorLines(st, 1, 2);
    CHECK(lines.front() == "T13 地板：一共 70 只，每种和石砖那块比");
    CHECK(lines[1] == "上半砖：35 格刷了 40 只，每格 1.1 只，照石砖该有 30 只");
    CHECK(lines[2] == "玻璃：35 格刷了 0 只，每格 0 只，照石砖该有 30 只");
    CHECK(lines[3] == "石砖：35 格刷了 30 只，每格 0.9 只");
    CHECK(lines[4] == "不在地板上的 2 只");
    CHECK(lines.back() == "样本还不够，大约还要刷 24 只");
    cols[{-8, 5}] = 10; // the stone bricks reach 40
    st = vv::ifd::floorStats(cols, patches, names, 2);
    CHECK(st.enough && st.more == 0);
    CHECK(vv::ifd::floorLines(st, 2, 2).front() == "T13 地板：2 段一共 80 只，每种和石砖那块比");

    vv::ifd::Result r;
    r.label   = "T12｜脚比床低 6 格";
    r.sec     = 720;
    r.spawned = 25;
    CHECK(vv::ifd::hLineShort(r) == "T12 脚比床低 6 格：12 分 0 秒 25 只，每小时 125，都在平台上");
    r.outside = 3;
    r.note    = "中途停了";
    CHECK(vv::ifd::hLineShort(r) == "T12 脚比床低 6 格：12 分 0 秒 25 只，每小时 125，不在平台上 3 只，中途停了");
    r.ys = {{276, 22}, {280, 3}};
    auto back = vv::ifd::resultFromJson(vv::ifd::toJson(r));
    CHECK(back.ys == r.ys);
    CHECK(!vv::ifd::toJson(r).contains("cols")); // only T9 and T13 rows carry the columns
}

TEST_CASE("ifd sites: the small village runs T12's seven layers and T13's floor, counting golems by layer and by floor patch") {
    FakeWorld w;
    Sites     s(w);
    w.sites        = &s;
    w.villagesRule = [&] { return smallVillage(w); };
    w.onSim        = [&] { smallSim(w); };
    auto cmd       = [&](char const* n) { s.command(n, w.pl); };

    cmd("h_build"); // not by the site: only a hint
    CHECK(w.seen("人不在场地旁边，先输 go_h"));
    cmd("go_h");
    CHECK(w.seen("到小村看台了，等 3 秒再输 h_build"));
    cmd("h_build");
    CHECK(w.seen("小村搭好了，接着输 h_v10 放村民"));
    CHECK_EQ(w.getB(HX, HY, HZ), "minecraft:bed");
    cmd("h_v10");
    w.advance(20 * 120, [&] { return w.seen("小村村民"); });
    CHECK(w.seen("中心床认上了，中心在床头 (3000, 282, -560)"));
    CHECK(w.seen("10 个村民放完了，输 h_work 让他们上班"));
    CHECK(w.seen("小村中心在床头 (3000, 282, -560)"));
    CHECK(w.seen("小村 20 张床，认了 10 张"));
    CHECK(w.seen("小村村民 10 个"));
    CHECK_EQ(w.count(VILLAGER), 10);
    CHECK_EQ(w.countBlocks("minecraft:bed"), 20);
    CHECK_EQ(w.countBlocks("minecraft:brewing_stand"), 10);
    CHECK(w.streams["tests"].back().value("kind", "") == "h_read" && w.streams["tests"].back().value("beds", 0) == 20);
    cmd("h_work");
    CHECK(w.seen("时间拨好了，15 秒后上班"));

    // T12: seven layers, one after the other.
    auto k0 = w.log.size();
    cmd("h_auto_a");
    CHECK(w.seen("自动跑开始：T12，平台七个高度，一共 7 段，每段 25 只或 20 分钟", k0));
    CHECK(w.board.contains("自动·共几段") && w.board["自动·共几段"] == 7);
    k0         = w.log.size();
    bool doneA = w.advance(20L * 60 * 60 * 5, [&] { return w.seen("自动跑完了", k0); });
    auto lines = w.startingWith({"T12 "}, k0);
    CHECK(doneA);
    CHECK_EQ(lines.size(), 7u);
    char const* heads[] = {"T12 脚比床低 6 格：", "T12 脚比床低 4 格：", "T12 脚比床低 2 格：", "T12 脚和床平齐：",
                           "T12 脚比床高 2 格：", "T12 脚比床高 4 格：", "T12 脚比床高 6 格："};
    for (std::size_t i = 0; i < lines.size() && i < 7; ++i) {
        CHECK(lines[i].starts_with(heads[i]));
        CHECK(has(lines[i], "都在平台上"));
    }
    CHECK(w.seen("第 4/7 段开始：T12 脚和床平齐", k0));
    std::vector<nlohmann::json> t12;
    for (auto const& j : w.streams["tests"]) {
        if (j.value("kind", "") == "t12") t12.push_back(j);
    }
    CHECK_EQ(t12.size(), 7u);
    for (std::size_t i = 0; i < t12.size() && i < 7; ++i) {
        CHECK_EQ(t12[i].value("foot", 99), d::kHFeet[i]);
        CHECK_EQ(t12[i].value("area", 0), 277);
        CHECK(t12[i]["ys"].size() == 1u && t12[i]["ys"].contains(std::to_string(d::kHPlatY[i] + 1)));
    }
    CHECK(w.countBlocks("minecraft:gold_block") > 0); // the last layer's gold
    CHECK(!w.board.contains("自动·共几段"));

    // T13: one floor of six patches, stops by itself once every floor expects 40 at the stone bricks' rate.
    cmd("go_h_top");
    k0 = w.log.size();
    cmd("h_auto_b");
    CHECK(w.seen("自动跑开始：T13，地板六种，一共 1 段，样本够了自己停", k0));
    bool doneB = w.advance(20L * 60 * 60 * 5, [&] { return w.seen("自动跑完了", k0); });
    CHECK(doneB);
    CHECK(w.seen("T13 样本够了", k0));
    auto t13 = w.startingWith({"T13 地板："}, k0);
    CHECK(t13.size() == 1u && has(t13[0], "都在平台上"));
    nlohmann::json floor;
    for (auto const& j : w.streams["tests"]) {
        if (j.value("kind", "") == "t13_floor") floor = j;
    }
    CHECK(floor.value("enough", false));
    CHECK(floor["rows"].size() == 6u && floor["rows"][4].value("golems", -1) == 0); // glass
    CHECK(floor["rows"].size() == 6u && floor["rows"][5].value("golems", 0) >= 40);  // stone bricks
    auto seg = std::find_if(w.streams["tests"].begin(), w.streams["tests"].end(), [](auto const& j) { return j.value("kind", "") == "t13"; });
    CHECK(seg != w.streams["tests"].end() && (*seg)["ys"].contains(std::to_string(d::kHFloorY)) && (*seg)["ys"].contains(std::to_string(d::kHFloorY + 1)));

    k0 = w.log.size();
    cmd("h_show");
    CHECK(w.seen("小村结果一共 8 段：", k0));
    CHECK(w.seen("玻璃：35 格刷了 0 只", k0));
    CHECK(w.seen("样本够了", k0));
    k0 = w.log.size();
    cmd("h_auto_b");
    CHECK(w.seen("T13 样本已经够了，要重测先输 h_forget", k0));

    // Gold maps: seven layers and the floor, then the floor is back.
    k0          = w.log.size();
    int maxGold = 0;
    cmd("h_maps");
    CHECK(w.seen("金块图一共 8 张，每张停 8 秒", k0));
    w.advance(20 * 200, [&] {
        maxGold = std::max(maxGold, w.countBlocks("minecraft:gold_block"));
        return w.seen("金块图放完了", k0);
    });
    CHECK(w.seen("金块图 8/8：T13 地板", k0));
    CHECK(maxGold >= 5);
    CHECK_EQ(w.countBlocks("minecraft:gold_block"), 0);
    CHECK_EQ(w.getB(d::kHPatches[4].x1, d::kHFloorY, d::kHPatches[4].z1), "minecraft:glass");

    // Results survive leaving and re-entering the world.
    {
        Sites again(w);
        k0 = w.log.size();
        again.command("h_show", w.pl);
        CHECK(w.seen("小村结果一共 8 段：", k0));
    }
    cmd("h_forget");
    k0 = w.log.size();
    cmd("h_show");
    CHECK(w.seen("小村还没计过时", k0));
    cmd("h_clear");
    CHECK_EQ(w.count(VILLAGER), 0);
    CHECK_EQ(w.getB(HX, HY, HZ), "minecraft:air");

    for (auto const& l : w.log) {
        bool bad = has(l, "出错了") || has(l, "不认识的指令") || has(l, "全失败了");
        if (bad) std::printf("    chat: %s\n", l.c_str());
        CHECK(!bad);
    }
    for (auto const& c : w.unknown) std::printf("    unknown command: %s\n", c.c_str());
    CHECK(w.unknown.empty());
    dump(lines);
    dump(t13);
}

TEST_CASE("ifd sites: the small village and the test village do not auto run together; leaving pauses, clearing stops it") {
    FakeWorld w;
    Sites     s(w);
    w.sites        = &s;
    w.villagesRule = [&] { return smallVillage(w); };
    w.onSim        = [&] { smallSim(w); };
    auto cmd       = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_h");
    auto k0 = w.log.size();
    cmd("h_auto_a");
    CHECK(w.seen("小村现在 0 个村民，先输 h_v10", k0));
    cmd("h_build");
    cmd("h_v10");
    w.advance(20 * 120, [&] { return w.seen("小村村民"); });
    cmd("h_work");
    cmd("h_auto_a");
    k0 = w.log.size();
    cmd("h_v10"); // blocked while running
    CHECK(w.seen("小村正在自动跑，先输 h_auto_stop", k0));
    k0 = w.log.size();
    cmd("t_auto_a");
    CHECK(w.seen("小村正在自动跑，先输 h_auto_stop", k0));
    w.advance(20L * 60 * 30, [&] { return w.seen("第 1/7 段开始"); });
    CHECK(w.seen("第 1/7 段开始"));
    w.pl = {3000.5, 300, -100};
    w.advance(20 * 120);
    CHECK(w.seen("人离开看台了"));
    cmd("go_h");
    w.advance(40);
    CHECK(w.seen("回到看台了"));
    k0 = w.log.size();
    cmd("h_build"); // rebuilding stops the run
    CHECK(w.seen("小村重搭或拆了，自动跑停了", k0));
    k0 = w.log.size();
    cmd("h_auto_stop");
    CHECK(w.seen("没在自动跑", k0));
    CHECK(w.unknown.empty());
}

// ---------- 12-06: monsters on the test platforms ----------

TEST_CASE("ifd sites: monsters in the test village and the small village go every second, the R sites keep theirs; mobs toggles") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto put = [&](char const* type, Vec3 p) {
        auto id   = w.nextId++;
        w.ents[id] = {type, p};
        return id;
    };
    auto zT  = put("minecraft:zombie", {TX + 3.5, P + 1.0, TZ + 2.5});            // on the test platform
    auto zT8 = put("minecraft:creeper", {TX + 120.5, P + 1.0, TZ + 0.5});         // on T8's runway
    auto zH  = put("minecraft:skeleton", {HX + 0.5, HY + 5.0, HZ + 3.5});         // on the small village's platform
    auto zR4 = put("minecraft:zombie", {2998.5, 287.0, 242.5});                   // R4's own zombie
    auto gol = put("minecraft:iron_golem", {TX + 5.5, P + 1.0, TZ + 5.5});
    auto vil = put(VILLAGER, {TX + 6.5, P - 5.0, TZ + 6.5});
    auto cat = put("minecraft:cat", {TX - 4.5, P + 1.0, TZ + 1.5});
    w.advance(25);
    CHECK(!w.ents.contains(zT));
    CHECK(!w.ents.contains(zT8));
    CHECK(!w.ents.contains(zH));
    CHECK(w.ents.contains(zR4));
    CHECK(w.ents.contains(gol));
    CHECK(w.ents.contains(vil));
    CHECK(w.ents.contains(cat));
    auto const& recs = w.streams["tests"];
    int         n    = 0;
    for (auto const& r : recs) {
        if (r.value("kind", "") == "mob_clear") n += r.value("n", 0);
    }
    CHECK_EQ(n, 3);

    auto k0 = w.log.size();
    s.command("mobs", w.pl);
    CHECK(w.seen("不清怪了", k0));
    CHECK(w.store["ifd"].value("mobs", true) == false);
    auto z2 = put("minecraft:zombie", {TX + 2.5, P + 1.0, TZ - 3.5});
    w.advance(45);
    CHECK(w.ents.contains(z2));

    // Kept in ifd.json: a new Sites (the world opened again) still leaves them.
    Sites s2(w);
    w.sites = &s2;
    w.advance(45);
    CHECK(w.ents.contains(z2));
    k0 = w.log.size();
    s2.command("mobs", w.pl);
    CHECK(w.seen("每秒清掉", k0));
    w.advance(25);
    CHECK(!w.ents.contains(z2));
}

// ---------- T14: villagers spread over the village (12-09) ----------

namespace {

int const WX = d::kWX, WZ = d::kWZ, WY = d::kWBedY;

bool inWideArea(Vec3 const& p) { return p.x >= WX - 30 && p.x < WX + 52 && p.z >= WZ - 28 && p.z < WZ + 36; }

// The game's village for T14 as the mod would read it (not the game's rule, only enough for the flow): the villager put in
// first (the cleric) holds the centre bed and the brewing stand, every other one the nearest free bed and composter. The claim
// table lists them in the order they were put in, or with the first one moved to the end (leadLast). The box is the starting
// box round the centre bed, stretched to every claimed POI outside it. Every villager has worked just now.
std::vector<vv::VillageSnapshot> wideVillage(FakeWorld const& w, bool leadLast, std::set<std::int64_t> const& babies) {
    std::vector<std::int64_t> men;
    for (auto const& [id, e] : w.ents) {
        if (e.type == VILLAGER && inWideArea(e.pos)) men.push_back(id); // ents is ordered by id: the order they were put in
    }
    if (men.empty()) return {};
    std::vector<BlockPos> beds, jobs;
    for (auto const& [k, name] : w.blocks) {
        auto [x, y, z] = k;
        if (!inWideArea({x + 0.5, static_cast<double>(y), z + 0.5})) continue;
        if (name == "minecraft:bed" && y == WY) beds.push_back({x, y, z});
        if (name == "minecraft:composter" || name == "minecraft:brewing_stand") jobs.push_back({x, y, z});
    }
    std::map<std::int64_t, std::optional<BlockPos>> bedOf, jobOf;
    std::set<std::tuple<int, int, int>>              taken;
    auto nearest = [&](Vec3 const& at, std::vector<BlockPos> const& from, auto&& want) -> std::optional<BlockPos> {
        std::optional<BlockPos> best;
        double                  bd = 1e9;
        for (auto const& p : from) {
            if (taken.contains({p.x, p.y, p.z}) || !want(p)) continue;
            double dd = std::hypot(p.x + 0.5 - at.x, p.z + 0.5 - at.z);
            if (dd < bd) bd = dd, best = p;
        }
        if (best) taken.insert({best->x, best->y, best->z});
        return best;
    };
    for (std::size_t i = 0; i < men.size(); ++i) {
        auto const& at = w.ents.at(men[i]).pos;
        bool        cl = i == 0;
        bedOf[men[i]]  = nearest(at, beds, [&](BlockPos const& p) { return cl == (p.x == WX && p.z == WZ); });
        jobOf[men[i]]  = nearest(at, jobs, [&](BlockPos const& p) { return cl == (w.getB(p.x, p.y, p.z) == "minecraft:brewing_stand"); });
    }
    std::vector<std::int64_t> order = men;
    if (leadLast && order.size() > 1) std::rotate(order.begin(), order.begin() + 1, order.end());
    vv::VillageSnapshot v;
    v.bounds = {
        {WX - 32.0, WY - 12.0, WZ - 32.0},
        {WX + 32.0, WY + 12.0, WZ + 32.0}
    };
    for (auto id : order) {
        for (auto const& [kind, poi] : {std::pair{0, bedOf[id]}, std::pair{2, jobOf[id]}}) {
            if (!poi) continue;
            vv::PoiInfo p;
            p.pos     = *poi;
            p.kind    = kind;
            p.ownerId = id;
            v.pois.push_back(p);
            v.bounds.min.x = std::min(v.bounds.min.x, static_cast<double>(poi->x));
            v.bounds.max.x = std::max(v.bounds.max.x, static_cast<double>(poi->x));
            v.bounds.min.z = std::min(v.bounds.min.z, static_cast<double>(poi->z));
            v.bounds.max.z = std::max(v.bounds.max.z, static_cast<double>(poi->z));
        }
    }
    for (auto const& p : beds) {
        if (!taken.contains({p.x, p.y, p.z})) v.pois.push_back({p, 0});
    }
    for (auto id : order) {
        vv::VillagerInfo d;
        d.id           = id;
        d.role         = 0;
        d.loaded       = true;
        d.pos          = w.ents.at(id).pos;
        d.type         = VILLAGER;
        d.variant      = 1;
        d.baby         = babies.contains(id);
        d.lastWorkTick = w.t;
        v.villagers.push_back(d);
    }
    return {v};
}

// Fake golems for T14, like smallSim: 1 tick in 700, on the topmost block of a random column of the 17x17 round the box
// centre, never on glass or a bed.
void wideSim(FakeWorld& w, std::function<std::vector<vv::VillageSnapshot>()> const& village) {
    if (w.rand() >= 1.0 / 700) return;
    if (std::abs(w.pl.z - WZ) > 80) return;
    auto vs = village();
    if (vs.empty()) return;
    int beds = static_cast<int>(std::count_if(vs[0].pois.begin(), vs[0].pois.end(), [](auto const& p) { return p.kind == 0; }));
    if (vs[0].villagers.size() < 10 || beds < 20) return;
    auto c = vv::boxCenterBlock(vs[0].bounds);
    int  x = c.x + static_cast<int>(std::floor(w.rand() * 17)) - 8;
    int  z = c.z + static_cast<int>(std::floor(w.rand() * 17)) - 8;
    for (int y = WY + 6; y >= WY - 6; --y) {
        auto b = w.getB(x, y, z);
        if (b == "minecraft:air") continue;
        if (b == "minecraft:glass" || b == "minecraft:bed") return;
        w.spawn(GOLEM, {x + 0.5, y + 1.0, z + 0.5});
        return;
    }
}

} // namespace

TEST_CASE("ifd data: T14 keeps the fields 14+ blocks off the centre bed and in the starting box, the moved east field out of it") {
    CHECK_EQ(std::size(d::kWBeds), 20u);
    CHECK_EQ(std::size(d::kWMen), 9u);
    CHECK(d::kWBeds[0].x == WX && d::kWBeds[0].z == WZ);
    int men = 0;
    for (auto const& f : d::kWFields) {
        men += f.men;
        CHECK((f.x1 > WX + 8 || f.x2 < WX - 8 || f.z1 > WZ + 8 || f.z2 < WZ - 8)); // off the 17x17
        CHECK(std::max({std::abs(f.x1 - WX), std::abs(f.x2 - WX), std::abs(f.z1 - WZ), std::abs(f.z2 - WZ)}) <= 32);
    }
    CHECK_EQ(men, 9);
    CHECK(d::kWFar.x1 - WX > 32);
    CHECK_EQ(std::string(d::kWFields[d::kWEast].name), "东区");
    FakeWorld w;
    for (auto c : d::kWBuild) w.run(std::string(c));
    int plat = 0;
    for (int dx = -8; dx <= 8; ++dx)
        for (int dz = -8; dz <= 8; ++dz) plat += w.getB(WX + dx, d::kWPlatY, WZ + dz) == "minecraft:stone_bricks" ? 1 : 0;
    CHECK_EQ(plat, 277);
    // 12-09 first run: farmers stepped from the composters onto two-high walls and fell off. The walls are three high now.
    for (auto const& f : d::kWFields) {
        for (int y = WY; y <= WY + 2; ++y) {
            CHECK_EQ(w.getB(f.x1, y, f.cz), "minecraft:glass");
            CHECK_EQ(w.getB(f.cx, y, f.z1), "minecraft:glass");
            CHECK_EQ(w.getB(f.x2, y, f.cz + 2), "minecraft:glass");
        }
        CHECK_EQ(w.getB(f.cx - 1, WY + 2, f.cz + 2), "minecraft:air");
    }
    CHECK_EQ(w.countBlocks("minecraft:bed"), 1); // the fields' beds wait for the centre bed's villager
    CHECK_EQ(w.countBlocks("minecraft:composter"), 0);
    CHECK_EQ(w.countBlocks("minecraft:water"), 4);
    CHECK(w.countBlocks("minecraft:wheat") > 0 && w.countBlocks("minecraft:carrots") > 0 && w.countBlocks("minecraft:potatoes") > 0);
    // Each farmer's own bed and composter, in his field, put down by the mod one at a time; the other ten beds after them.
    CHECK_EQ(std::size(d::kWManBed), 9u);
    CHECK_EQ(std::size(d::kWManJob), 9u);
    CHECK_EQ(std::size(d::kWRestBeds), 10u);
    auto inF = [](d::Field const& f, int x, int z) { return x > f.x1 && x < f.x2 && z > f.z1 && z < f.z2; };
    std::size_t k = 0;
    for (auto const& f : d::kWFields) {
        for (int i = 0; i < f.men; ++i, ++k) {
            CHECK(inF(f, d::kWMen[k].x, d::kWMen[k].z));
            CHECK(inF(f, d::kWManBed[k].x, d::kWManBed[k].z));
            CHECK(inF(f, d::kWManJob[k].x, d::kWManJob[k].z));
        }
    }
    CHECK_EQ(std::size(d::kWFarBed), 3u);
    CHECK_EQ(std::size(d::kWFarJob), 3u);
    CHECK_EQ(std::size(d::kWFarRest), 2u);
    for (auto const& b : d::kWFarBed) CHECK(inF(d::kWFar, b.x, b.z));
    for (auto const& b : d::kWFarJob) CHECK(inF(d::kWFar, b.x, b.z));
    for (auto const& b : d::kWFarRest) CHECK(inF(d::kWFar, b.x, b.z));
    for (auto c : d::kWFarBuild) w.run(std::string(c));
    CHECK_EQ(w.countBlocks("minecraft:composter"), 0);
    CHECK_EQ(w.countBlocks("minecraft:bed"), 1);
    CHECK(w.unknown.empty());
}

TEST_CASE("ifd sites: T14 puts a cleric on the centre bed and nine farmers in four fields, runs A, moves the east field out, runs B") {
    FakeWorld              w;
    Sites                  s(w);
    w.sites       = &s;
    bool                   leadLast = false;
    std::set<std::int64_t> babies;
    auto village   = [&] { return wideVillage(w, leadLast, babies); };
    w.villagesRule = village;
    w.onSim        = [&] { wideSim(w, village); };
    auto cmd       = [&](char const* n) { s.command(n, w.pl); };

    cmd("t14_build");
    CHECK(w.seen("人不在场地旁边，先输 go_t14"));
    cmd("go_t14");
    CHECK(w.seen("到 T14 看台了，等 3 秒再输 t14_build"));
    cmd("t14_build");
    CHECK(w.seen("T14 场地搭好了，接着输 t14_v10 放村民"));
    cmd("t14_auto");
    CHECK(w.seen("T14 现在中心床旁边 0 个、四个区 0 个村民，先输 t14_v10"));
    cmd("t14_v10");
    w.advance(20 * 120, [&] { return w.seen("输 t14_work 拨到上班，再输 t14_auto"); });
    CHECK(w.seen("中心床认上了，中心在床头 (3000, 282, -960)"));
    CHECK(w.seen("放完了：中心床旁边 1 个牧师，四个区 9 个农民"));
    CHECK(w.seen("T14 中心在床头 (3000, 282, -960)"));
    CHECK(w.seen("名单第一的村民，床在中心床"));
    CHECK(w.seen("20 张床认了 10 张，堆肥桶和酿造台 10 个认了 10 个"));
    CHECK(w.seen("成年村民 10 个，过去一天上过班 10 个（要 8 个）"));
    CHECK_EQ(w.count(VILLAGER), 10);
    CHECK_EQ(w.countBlocks("minecraft:bed"), 20);
    CHECK_EQ(w.countBlocks("minecraft:composter"), 9);
    CHECK_EQ(w.countBlocks("minecraft:brewing_stand"), 1);
    // One farmer at a time, after his own bed and composter (12-09 second run: with every bed and composter down at once the
    // game handed them out in its own order, farmers took beds and composters in other fields); the other ten beds after
    // the last farmer.
    auto first = [&](std::string const& p, long from = 0) {
        for (auto i = static_cast<std::size_t>(from); i < w.ran.size(); ++i) {
            if (w.ran[i].starts_with(p)) return static_cast<long>(i);
        }
        return -1L;
    };
    auto last = [&](std::string const& p) {
        for (auto i = w.ran.size(); i-- > 0;) {
            if (w.ran[i].starts_with(p)) return static_cast<long>(i);
        }
        return -1L;
    };
    auto bedCmd = [&](int x, int z) { return std::format("setblock {} {} {} bed", x, WY, z); };
    auto jobCmd = [&](int x, int z) { return std::format("setblock {} {} {} composter", x, WY, z); };
    long prev   = 0;
    for (std::size_t k = 0; k < std::size(d::kWMen); ++k) {
        auto bed = first(bedCmd(d::kWManBed[k].x, d::kWManBed[k].z));
        auto job = first(jobCmd(d::kWManJob[k].x, d::kWManJob[k].z));
        auto man = first(std::format("summon villager {} {} {} ", d::kWMen[k].x, d::kWMen[k].y, d::kWMen[k].z));
        CHECK(prev < bed);
        CHECK(prev < job);
        CHECK(bed < man);
        CHECK(job < man);
        prev = man;
    }
    for (auto const& b : d::kWRestBeds) CHECK(first(bedCmd(b.x, b.z)) > prev);
    CHECK(w.seen("9 个农民都认上了自己区里的床和堆肥桶"));
    auto k0 = w.log.size();
    cmd("t14_v10");
    CHECK(w.seen("T14 已经放过村民了，要重来先输 t14_build", k0));
    cmd("t14_work");

    // A baby goes as soon as the village is read.
    auto baby = w.spawn(VILLAGER, {d::kWFields[0].cx + 0.5, static_cast<double>(WY), d::kWFields[0].cz + 1.5});
    babies.insert(baby);
    w.advance(40);
    CHECK(!w.ents.contains(baby));
    CHECK(std::any_of(w.streams["tests"].begin(), w.streams["tests"].end(), [](auto const& j) { return j.value("kind", "") == "t14_baby"; }));

    k0 = w.log.size();
    cmd("t14_auto");
    CHECK(w.seen("T14 自动跑开始：A、B 两段，每段 100 只或 80 分钟", k0));
    bool flipped = false;
    bool done    = w.advance(20L * 60 * 60 * 8, [&] {
        if (!flipped && w.seen("T14 A（四个区都在初始盒子里）段开始", k0)) leadLast = flipped = true; // a farmer leads the claim table
        return w.seen("T14 自动跑完了", k0);
    });
    CHECK(done);
    CHECK(w.seen("T14 名单第一的村民换了，他的床在", k0));
    CHECK(w.seen("东区挪到离中心床 40～48 格了", k0));
    CHECK(w.seen("挪远的东区放好了：3 个农民认上了新床和堆肥桶，床放回 20 张，10 秒后开始 B 段", k0));
    // The move: the spare beds out first (no free bed but the moved field's), the farmers over, then the moved field's beds
    // and composters one at a time, the spare beds back last.
    {
        auto tp   = first("tp @e[type=villager_v2");
        auto out  = first(std::format("fill {} {} {} {} {} {} air", d::kWRestBeds[0].x, WY, d::kWRestBeds[0].z - 1, d::kWRestBeds[0].x, WY,
                                      d::kWRestBeds[0].z));
        long prevF = tp;
        CHECK(out >= 0);
        CHECK(out < tp);
        for (std::size_t i = 0; i < std::size(d::kWFarBed); ++i) {
            auto bed = first(bedCmd(d::kWFarBed[i].x, d::kWFarBed[i].z), tp);
            auto job = first(jobCmd(d::kWFarJob[i].x, d::kWFarJob[i].z), tp);
            CHECK(prevF < bed);
            CHECK(prevF < job);
            prevF = std::max(bed, job);
        }
        for (auto const& b : d::kWFarRest) CHECK(first(bedCmd(b.x, b.z), tp) > prevF);
        CHECK(last(bedCmd(d::kWRestBeds[0].x, d::kWRestBeds[0].z)) > prevF);
    }
    CHECK(w.seen("T14 B（东区挪到 40～48 格外）段开始", k0));
    CHECK(w.seen("T14 中心挪了：(3000, 282, -960) → ", k0));
    std::vector<nlohmann::json> segs;
    for (auto const& j : w.streams["tests"]) {
        if (j.value("kind", "") == "t14") segs.push_back(j);
    }
    CHECK_EQ(segs.size(), 2u);
    if (segs.size() == 2) {
        CHECK_EQ(segs[0].value("seg", ""), "a");
        CHECK_EQ(segs[0].value("spawned", 0), 100);
        CHECK_EQ(segs[0].value("onPlat", 0), 100);
        CHECK(segs[0].value("leadChanges", 0) >= 1);
        CHECK_EQ(segs[0].value("centreMoves", -1), 0);
        CHECK_EQ(segs[1].value("seg", ""), "b");
        CHECK(segs[1].value("centreMoves", 0) + (segs[1].value("onBed", 0) < segs[1].value("reads", 0) ? 1 : 0) >= 1);
    }
    // The east field is out: its farmers stand in the moved field, its old blocks are gone.
    auto const& e = d::kWFields[d::kWEast];
    CHECK_EQ(w.getB(e.cx, WY - 1, e.cz), "minecraft:air");
    int far = 0;
    for (auto const& [id, en] : w.ents) {
        if (en.type == VILLAGER && en.pos.x >= d::kWFar.x1 && en.pos.x < d::kWFar.x2 + 1) ++far;
    }
    CHECK_EQ(far, d::kWFar.men);
    CHECK_EQ(w.countBlocks("minecraft:bed"), 20);
    auto lines = w.startingWith({"T14 A（四个区都在初始盒子里）：", "T14 B（东区挪到 40～48 格外）："}, k0);
    CHECK_EQ(lines.size(), 2u);
    if (lines.size() == 2) {
        CHECK(has(lines[0], "平台上 100；中心在床头 100%，段里挪了 0 次"));
        CHECK(has(lines[1], "（最后读到 (3008, 282, -960)）")); // the box stretched east to the moved field
    }
    k0 = w.log.size();
    cmd("t14_auto");
    CHECK(w.seen("东区已经挪远了（B 段跑过），要重跑先输 t14_build", k0));

    // Results survive leaving and re-entering the world.
    {
        Sites again(w);
        k0 = w.log.size();
        again.command("t14_show", w.pl);
        CHECK(w.seen("T14 结果一共 2 段：", k0));
    }
    cmd("t14_forget");
    k0 = w.log.size();
    cmd("t14_show");
    CHECK(w.seen("T14 还没计过时", k0));
    cmd("t14_clear");
    CHECK_EQ(w.count(VILLAGER), 0);
    CHECK_EQ(w.getB(WX, WY, WZ), "minecraft:air");

    for (auto const& l : w.log) {
        bool bad = has(l, "出错了") || has(l, "不认识的指令") || has(l, "全失败了") || has(l, "指令失败");
        if (bad) std::printf("    chat: %s\n", l.c_str());
        CHECK(!bad);
    }
    for (auto const& c : w.unknown) std::printf("    unknown command: %s\n", c.c_str());
    CHECK(w.unknown.empty());
    dump(lines);
}

// 12-09 third run: count_start was on at the T14 stand, so golems on the platform were tagged for the counter and never
// went to T14, the one left alive took the village's only golem place and nothing more came. T14's own come first now.
TEST_CASE("ifd sites: T14 takes its golems even while count_start counts round the stand") {
    FakeWorld w;
    Sites     s(w);
    w.sites  = &s;
    auto cmd = [&](char const* n) { s.command(n, w.pl); };
    cmd("go_t14");
    cmd("t14_build");
    cmd("count_start");
    CHECK(w.seen("开始计数"));
    auto g = w.spawn(GOLEM, {WX + 2.5, d::kWPlatY + 1.0, WZ - 6.5}); // where one stayed on 12-09
    w.advance(5);
    CHECK(!w.ents.contains(g));
    CHECK(std::any_of(w.streams["tests"].begin(), w.streams["tests"].end(), [](auto const& j) { return j.value("kind", "") == "t14_golem"; }));
}

// 12-09 first run: in two of three fills a farmer went to the head of the claim table and the centre followed him to his bed
// in a field. The user wants the case where it stays: the site is built again and the villagers put in again, up to 8 tries.
TEST_CASE("ifd sites: T14 builds again and puts the villagers in again while a farmer leads the claim table, 8 tries at most") {
    FakeWorld              w;
    Sites                  s(w);
    w.sites                         = &s;
    bool                   leadLast = true;
    std::set<std::int64_t> babies;
    auto village   = [&] { return wideVillage(w, leadLast, babies); };
    w.villagesRule = village;
    auto cmd       = [&](char const* n) { s.command(n, w.pl); };
    auto retries   = [&] {
        return std::count_if(w.streams["tests"].begin(), w.streams["tests"].end(), [](auto const& j) { return j.value("kind", "") == "t14_retry"; });
    };

    cmd("go_t14");
    cmd("t14_build");
    auto k0   = w.log.size();
    cmd("t14_v10");
    bool done = w.advance(20 * 60 * 10, [&] {
        if (leadLast && w.seen("自动重搭再放第 2 遍", k0)) leadLast = false; // the second try keeps the cleric first
        return w.seen("输 t14_work 拨到上班，再输 t14_auto", k0);
    });
    CHECK(done);
    CHECK(w.seen("T14 第 1 遍放村民时中心跳走了（名单第一的村民床在", k0));
    CHECK(w.seen("放完了：中心床旁边 1 个牧师，四个区 9 个农民", k0));
    CHECK(w.seen("T14 中心在床头 (3000, 282, -960)", k0));
    CHECK(w.seen("名单第一的村民，床在中心床", k0));
    CHECK_EQ(w.count(VILLAGER), 10);
    CHECK_EQ(w.countBlocks("minecraft:bed"), 20);
    CHECK_EQ(retries(), 1);
    k0 = w.log.size();
    w.advance(20 * 60);
    CHECK(!w.seen("自动重搭", k0));

    // A farmer always first: the 8th try is put in in full and left standing, to be run as it is or tried again.
    leadLast = true;
    cmd("t14_build");
    k0   = w.log.size();
    cmd("t14_v10");
    done = w.advance(20 * 60 * 30, [&] { return w.seen("T14 试了 8 遍，中心每遍都跳走了", k0); });
    CHECK(done);
    CHECK(w.seen("自动重搭再放第 8 遍", k0));
    CHECK(!w.seen("自动重搭再放第 9 遍", k0));
    CHECK(w.seen("放完了：中心床旁边 1 个牧师，四个区 9 个农民", k0));
    CHECK_EQ(w.count(VILLAGER), 10);
    CHECK_EQ(retries(), 1 + 8);
    k0 = w.log.size();
    w.advance(20 * 60);
    CHECK(!w.seen("自动重搭", k0));

    for (auto const& l : w.log) {
        bool bad = has(l, "出错了") || has(l, "不认识的指令") || has(l, "全失败了") || has(l, "指令失败");
        if (bad) std::printf("    chat: %s\n", l.c_str());
        CHECK(!bad);
    }
    CHECK(w.unknown.empty());
}
