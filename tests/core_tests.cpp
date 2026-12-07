#include "check.h"

#include <algorithm>
#include <map>
#include <tuple>

#include "core/Records.h"

using check::blockWithFile;
using check::readLines;
using check::tempDir;
using check::unblock;

namespace fs = std::filesystem;

static fs::path u8(char const* s) {
    std::string_view v(s);
    return fs::path(std::u8string(reinterpret_cast<char8_t const*>(v.data()), v.size()));
}

TEST_CASE("recordFile splits by world and cleans names") {
    auto p = vv::recordFile("D:/x", "a/b:c?", "golems");
    CHECK_EQ(p, fs::path("D:/x") / "a_b_c_" / "golems.jsonl");
    CHECK_EQ(vv::recordFile("D:/x", "  . ", "s").parent_path().filename(), fs::path("world"));
    CHECK_EQ(vv::recordFile("D:/x", "测试世界", "claims"), fs::path("D:/x") / u8("测试世界") / "claims.jsonl");
}

TEST_CASE("JsonlSink writes nothing outside a world and reports a failure once") {
    auto dir    = tempDir();
    int  errors = 0;
    vv::JsonlSink sink(dir, [&](std::string const&) { ++errors; });
    CHECK(!sink.write("golems", {{"t", 1}, {"kind", "spawn"}}));
    CHECK_EQ(errors, 0);

    sink.setWorld("w");
    blockWithFile(dir / "w");
    CHECK(!sink.write("golems", {{"t", 2}, {"kind", "spawn"}}));
    CHECK(!sink.write("golems", {{"t", 3}, {"kind", "spawn"}}));
    CHECK_EQ(errors, 1);

    unblock(dir / "w");
    CHECK(sink.write("golems", {{"t", 4}, {"kind", "spawn"}}));
    auto lines = readLines(dir / "w" / "golems.jsonl");
    CHECK_EQ(lines.size(), 1u);
    CHECK(!lines.empty() && nlohmann::json::parse(lines[0])["t"] == 4);

    blockWithFile(dir / "w2");
    sink.setWorld("w2");
    CHECK(!sink.write("golems", {{"t", 5}, {"kind", "spawn"}}));
    CHECK_EQ(errors, 2);
}

TEST_CASE("per-world JSON files: written whole and read back; missing or broken files read as empty") {
    auto dir  = tempDir();
    auto file = vv::worldFile(dir, "测试世界", "ifd.json");
    CHECK_EQ(file, dir / u8("测试世界") / "ifd.json");
    CHECK(!vv::readJsonFile(file));
    nlohmann::json v = {
        {"back", {1.5, 64, -2}}
    };
    CHECK(vv::writeJsonFile(file, v));
    auto back = vv::readJsonFile(file);
    CHECK(back && *back == v);
    CHECK(!fs::exists(fs::path(file.native() + L".tmp")));
    CHECK(vv::writeJsonFile(file, nlohmann::json::array()));
    auto again = vv::readJsonFile(file);
    CHECK(again && again->is_array() && again->empty());
    std::ofstream(file, std::ios::binary | std::ios::trunc) << "{broken";
    CHECK(!vv::readJsonFile(file));
    blockWithFile(dir / "x");
    CHECK(!vv::writeJsonFile(vv::worldFile(dir, "x", "ifd.json"), v));
}

// ---------- Geometry and formula (village-view 1.1.0 cases, workbench tests #6, #24, #31) ----------

#include "core/SpawnRules.h"
#include "core/VillageFormula.h"
#include "core/VillageStatus.h"

TEST_CASE("#6: lone POI at (-5,100,-4) gives box 64x24x64 and spawn range 17x13x17") {
    auto box = vv::villageBox({-5, 100, -4});
    CHECK_EQ(box, (vv::RealBox{{-37, 88, -36}, {27, 112, 28}}));
    CHECK_EQ(vv::spawnBox(box), (vv::BlockBox{{-13, 94, -12}, {3, 106, 4}}));
}

TEST_CASE("real bounds read in game: centre is the bed, spawn range around it") {
    vv::RealBox bounds{{-27, -72, -34}, {37, -48, 30}};
    CHECK_EQ(vv::boxCenterBlock(bounds), (vv::BlockPos{5, -60, -2}));
    CHECK_EQ(vv::spawnBox(bounds), (vv::BlockBox{{-3, -66, -10}, {13, -54, 6}}));
}

TEST_CASE("#31: activation range = box grown by simulation distance x 8") {
    auto act = vv::activationBox(vv::villageBox({-5, 100, -4}), 4);
    CHECK_EQ(act, (vv::RealBox{{-69, 56, -68}, {59, 144, 60}}));
}

TEST_CASE("edge and slice points") {
    CHECK_EQ(vv::edgePoints({{0, 0, 0}, {1, 1, 1}}, 1).size(), 8u);
    CHECK_EQ(vv::edgePoints({{0, 0, 0}, {2, 1, 1}}, 1).size(), 12u);
    CHECK(vv::slicePoints({{0, 0, 0}, {2, 2, 2}}, 5, 1).empty());
    CHECK_EQ(vv::slicePoints({{0, 0, 0}, {2, 2, 2}}, 1, 1).size(), 8u);
}

TEST_CASE("golemRecord: ring from the centre, spot, cap") {
    auto r = vv::golemRecord({3000, 282, -160}, {3008.5, 287, -159.5}, 30, 2);
    CHECK_EQ(r.ring, 8);
    CHECK_EQ(r.spot, std::string("正中"));
    CHECK_EQ(r.cap, 3);
    CHECK_EQ(r.used, 2);
    auto c = vv::golemRecord({3000, 282, -160}, {3000.02, 287, -160.98}, 9, 0);
    CHECK_EQ(c.ring, 1);
    CHECK_EQ(c.spot, std::string("角上"));
    CHECK_EQ(c.cap, 0);
    CHECK_EQ(vv::golemRecord({0, 0, 0}, {0.3, 0, 0.5}, 10, 0).spot, std::string("别处"));
}

// ---------- Spawnable cells (1.1.0 cases, #8, #9, #10, #12, #28, #30) ----------

static vv::BlockInfo blk(char const* id, std::optional<std::string> half = std::nullopt) {
    vv::BlockInfo b;
    b.typeId       = id;
    b.verticalHalf = std::move(half);
    return b;
}

static vv::BlockReader reader(std::map<std::tuple<int, int, int>, vv::BlockInfo> blocks) {
    return [blocks = std::move(blocks)](int x, int y, int z) -> std::optional<vv::BlockInfo> {
        auto it = blocks.find({x, y, z});
        if (it != blocks.end()) return it->second;
        vv::BlockInfo air;
        air.typeId = "minecraft:air";
        air.isAir  = true;
        return air;
    };
}

TEST_CASE("#8: two layers, only the top one spawns") {
    auto spots = vv::findSpawnableSpots(
        {{0, 94, 0}, {0, 106, 0}},
        reader({{{0, 103, 0}, blk("minecraft:smooth_stone")}, {{0, 95, 0}, blk("minecraft:smooth_stone")}})
    );
    CHECK_EQ(spots.size(), 1u);
    CHECK(!spots.empty() && spots[0] == (vv::BlockPos{0, 104, 0}));
}

TEST_CASE("#12: 3 blocks of headroom spawn, 2 (stone/glass/leaves) and 2.5 (top slab) do not") {
    std::map<std::tuple<int, int, int>, vv::BlockInfo> base{{{0, 103, 0}, blk("minecraft:smooth_stone")}};
    auto ok3 = base;
    ok3[{0, 107, 0}] = blk("minecraft:stone");
    CHECK_EQ(vv::findSpawnableSpots({{0, 100, 0}, {0, 106, 0}}, reader(ok3)).size(), 1u);
    for (auto ceil : {blk("minecraft:stone"), blk("minecraft:glass"), blk("minecraft:oak_leaves"), blk("minecraft:smooth_stone_slab", "top")}) {
        auto b          = base;
        b[{0, 106, 0}] = ceil;
        CHECK(vv::findSpawnableSpots({{0, 100, 0}, {0, 105, 0}}, reader(b)).empty());
    }
}

TEST_CASE("#9 #30 #10: glass blocks itself and the 8 around; a snow layer only itself") {
    std::map<std::tuple<int, int, int>, vv::BlockInfo> floor;
    for (int x = -3; x <= 3; ++x)
        for (int z = -3; z <= 3; ++z) floor[{x, 103, z}] = blk("minecraft:smooth_stone");
    auto glass         = floor;
    glass[{0, 104, 0}] = blk("minecraft:glass");
    CHECK_EQ(vv::findSpawnableSpots({{-2, 103, -2}, {2, 105, 2}}, reader(glass)).size(), 16u);
    auto snow         = floor;
    snow[{0, 104, 0}] = blk("minecraft:snow_layer");
    auto spots        = vv::findSpawnableSpots({{-2, 103, -2}, {2, 105, 2}}, reader(snow));
    CHECK_EQ(spots.size(), 24u);
    CHECK(std::find(spots.begin(), spots.end(), vv::BlockPos{0, 104, 0}) == spots.end());
    CHECK(std::find(spots.begin(), spots.end(), vv::BlockPos{1, 104, 1}) != spots.end());
}

TEST_CASE("nether portal: the cells beside it still spawn, nothing spawns inside it (recording 12-07)") {
    std::map<std::tuple<int, int, int>, vv::BlockInfo> world;
    for (int x = -3; x <= 3; ++x)
        for (int z = -3; z <= 3; ++z) world[{x, 103, z}] = blk("minecraft:smooth_stone");
    for (int x = -3; x <= 3; ++x) {
        world[{x, 103, 0}] = blk("minecraft:obsidian");
        for (int y = 104; y <= 106; ++y) world[{x, y, 0}] = blk("minecraft:portal");
    }
    auto spots = vv::findSpawnableSpots({{-2, 103, -2}, {2, 105, 2}}, reader(world));
    CHECK_EQ(spots.size(), 20u);
    CHECK(std::find(spots.begin(), spots.end(), vv::BlockPos{0, 104, 1}) != spots.end());
    CHECK(std::find(spots.begin(), spots.end(), vv::BlockPos{0, 104, 0}) == spots.end());
}

TEST_CASE("#28: beds and glass are not floors; top slab is, bottom slab is not") {
    auto bed = blk("minecraft:bed");
    CHECK(!vv::isValidSpawnFloor(&bed));
    auto glass = blk("minecraft:glass");
    CHECK(!vv::isValidSpawnFloor(&glass));
    auto bottom = blk("minecraft:smooth_stone_slab", "bottom");
    CHECK(!vv::isValidSpawnFloor(&bottom));
    auto top = blk("minecraft:smooth_stone_slab", "top");
    CHECK(vv::isValidSpawnFloor(&top));
    CHECK(vv::findSpawnableSpots({{0, 100, 0}, {1, 102, 0}}, reader({{{0, 100, 0}, bed}, {{1, 100, 0}, glass}})).empty());
}

TEST_CASE("chunk not loaded: the column is skipped, nothing is invented") {
    vv::BlockReader none = [](int, int, int) -> std::optional<vv::BlockInfo> { return std::nullopt; };
    CHECK(vv::findSpawnableSpots({{0, 0, 0}, {2, 2, 2}}, none).empty());
}

TEST_CASE("parseStateFlags reads slab half, stairs, gates and bed halves from SNBT") {
    auto slab = vv::parseStateFlags(R"({"name":"minecraft:oak_slab","states":{"minecraft:vertical_half":"top"},"version":1})");
    CHECK(slab.verticalHalf == std::optional<std::string>("top"));
    auto gate = vv::parseStateFlags(R"({"states":{"direction":0,"in_wall_bit":0b,"open_bit":1b}})");
    CHECK(gate.openBit);
    auto stairs = vv::parseStateFlags("{\"states\": {\"upside_down_bit\": 1b, \"weirdo_direction\": 2}}");
    CHECK(stairs.upsideDown);
    auto bed = vv::parseStateFlags(R"({"states":{"direction":0,"head_piece_bit":0b,"occupied_bit":0b}})");
    CHECK(bed.headPiece == std::optional<bool>(false));
    CHECK(!vv::parseStateFlags(R"({"states":{}})").headPiece);
}

// ---------- Village stats from real data (#34, #35, worked in the last day) ----------

TEST_CASE("villageStats and conditions from a read snapshot") {
    vv::VillageSnapshot v;
    v.pois = {
        {{0, 0, 0}, 0, "bed", std::int64_t{1}, 1, 1},
        {{2, 0, 0}, 0, "bed", std::nullopt, 0, 1},
        {{4, 0, 0}, 2, "grindstone", std::int64_t{1}, 1, 1},
    };
    auto villager = [](std::int64_t id, int variant, bool baby, std::optional<std::uint64_t> work) {
        vv::VillagerInfo i;
        i.id           = id;
        i.role         = 0;
        i.loaded       = true;
        i.type         = "minecraft:villager_v2";
        i.variant      = variant;
        i.baby         = baby;
        i.lastWorkTick = work;
        return i;
    };
    vv::VillagerInfo golem;
    golem.id     = 9;
    golem.role   = 1;
    golem.loaded = true;
    golem.type   = "minecraft:iron_golem";
    v.villagers  = {villager(1, 9, false, 49900), villager(2, 14, false, std::nullopt), villager(3, 0, true, std::nullopt), golem};
    auto s       = vv::villageStats(v, 50000);
    CHECK_EQ(s.beds, 2);
    CHECK_EQ(s.bedsClaimed, 1);
    CHECK_EQ(s.jobsitesClaimed, 1);
    CHECK_EQ(s.adults, 2);
    CHECK_EQ(s.babies, 1);
    CHECK_EQ(s.nitwits, 1);
    CHECK_EQ(s.employed, 1);
    CHECK_EQ(s.worked, 1);
    CHECK_EQ(s.defenders, 1);
    CHECK_EQ(vv::villageStats(v, 49900 + 24000).worked, 0);

    auto c = vv::evaluateConditions(s);
    CHECK(!c.allOk);
    CHECK_EQ(c.missing.size(), 3u);
    auto bar = vv::formatActionBar(s, c, true, 0);
    CHECK(bar.starts_with("读到：床2/认1"));
    CHECK(bar.find("位0!") != std::string::npos);
    CHECK(bar.find("中心:") != std::string::npos);
    CHECK(bar.find("| 傀儡1 |") != std::string::npos);
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0); // a crash still shows what ran before it
    bool verbose = std::getenv("VV_VERBOSE") != nullptr;
    int  passed = 0, failed = 0;
    for (auto const& c : check::registry()) {
        if (verbose) std::printf("RUN %s\n", c.name);
        int before = check::failures();
        try {
            c.fn();
        } catch (std::exception const& e) {
            ++check::failures();
            std::printf("  FAIL exception: %s\n", e.what());
        }
        if (check::failures() == before) {
            ++passed;
        } else {
            ++failed;
            std::printf("FAILED: %s\n", c.name);
        }
    }
    std::printf("core-tests: %d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
