// villages.jsonl: centre moves (which bed, whose, where that villager stands in the game's own tables) and golems
// joining or leaving the village's golem list (how far away they were when they stopped taking a place).

#include "check.h"

#include <cmath>

#include "core/VillageChanges.h"

namespace {

using vv::BlockPos;
using vv::ClaimEntry;
using vv::VillageState;

constexpr std::int64_t A = 101, B = 102, C = 103, G1 = 201, G2 = 202, G3 = 203;

VillageState state(BlockPos center, std::vector<ClaimEntry> claims, std::vector<std::int64_t> villagers, std::vector<std::int64_t> golems) {
    VillageState s;
    s.center    = center;
    s.bounds    = {
        {center.x - 32.0, center.y - 12.0, center.z - 32.0},
        {center.x + 33.0, center.y + 13.0, center.z + 33.0}
    };
    s.claims    = std::move(claims);
    s.villagers = std::move(villagers);
    s.golems    = std::move(golems);
    return s;
}

} // namespace

TEST_CASE("village changes: the centre moving to another bed names its villager and its place in both tables") {
    auto before = state({0, 100, 0}, {{A, BlockPos{0, 100, 0}}, {B, BlockPos{6, 100, 3}}, {C, BlockPos{1, 100, 0}}}, {A, B, C}, {});
    auto after  = state({6, 100, 3}, {{B, BlockPos{6, 100, 3}}, {A, std::nullopt}, {C, BlockPos{1, 100, 0}}}, {B, A, C}, {});

    CHECK(!vv::centerRecord(5, "v", nullptr, nullptr));
    CHECK(!vv::centerRecord(5, "v", &before, &before)); // stayed put: nothing to write
    auto seen = vv::centerRecord(5, "v", nullptr, &before);
    CHECK(seen && (*seen)["kind"] == "seen" && (*seen)["owner"] == A);

    auto moved = vv::centerRecord(9, "v", &before, &after);
    CHECK(moved.has_value());
    auto const& r = *moved;
    CHECK(r["kind"] == "center");
    CHECK(r["before"]["owner"] == A);
    CHECK(r["after"]["owner"] == B);
    CHECK(r["after"]["center"] == nlohmann::json::array({6, 100, 3}));
    CHECK(r["newOwnerRanks"]["claimsBefore"] == 2);
    CHECK(r["newOwnerRanks"]["claimsAfter"] == 1);
    CHECK(r["newOwnerRanks"]["villagersBefore"] == 2);
    CHECK(r["newOwnerRanks"]["villagersAfter"] == 1);
    CHECK(r["oldOwnerRanks"]["claimsAfter"] == 2);
    CHECK(r["claimsAfter"][1][1].is_null()); // A lost its bed

    auto gone = vv::centerRecord(12, "v", &after, nullptr);
    CHECK(gone && (*gone)["kind"] == "gone");
}

TEST_CASE("village changes: golems leaving the golem list are recorded with how far they were") {
    auto before = state({0, 100, 0}, {}, {A}, {G1, G2});
    auto after  = state({0, 100, 0}, {}, {A}, {G2, G3});
    auto where  = [](std::int64_t id) -> std::optional<vv::Vec3> {
        if (id == G1) return vv::Vec3{0.5, 100, 133.5}; // 100.5 blocks past the box edge at z = 33
        if (id == G3) return vv::Vec3{2.5, 101, 2.5};
        return std::nullopt;
    };
    auto recs = vv::golemListRecords(20, "v", before, after, where);
    CHECK_EQ(recs.size(), 2u);
    bool left = false, joined = false;
    for (auto const& r : recs) {
        if (r["kind"] == "golem_left") {
            left = true;
            CHECK(r["golem"] == G1);
            CHECK(r["alive"] == true);
            CHECK(std::abs(r["boxDist"].get<double>() - 100.5) < 1e-9);
            CHECK(r["places"] == 2);
        }
        if (r["kind"] == "golem_joined") {
            joined = true;
            CHECK(r["golem"] == G3);
            CHECK(r["boxDist"] == 0.0);
        }
    }
    CHECK(left && joined);
    // A golem that died: not found any more.
    auto died = vv::golemListRecords(21, "v", after, state({0, 100, 0}, {}, {A}, {G3}), [](std::int64_t) { return std::nullopt; });
    CHECK(died.size() == 1u && died[0]["alive"] == false && died[0]["boxDist"].is_null());
}

TEST_CASE("village changes: distance to the box") {
    vv::RealBox b{
        {0, 0, 0},
        {10, 10, 10}
    };
    CHECK_EQ(vv::boxDistance(b, {5, 5, 5}), 0.0);
    CHECK_EQ(vv::boxDistance(b, {20, 5, 5}), 10.0);
    CHECK_EQ(vv::boxDistance(b, {13, 5, -4}), 5.0);
}
