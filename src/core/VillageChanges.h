#pragma once
// Village-level changes for villages.jsonl (12-03), to find out by recording rather than guessing:
// - which bed a village moves its centre to when the first bed goes, and whether that is the villager first in the
//   game's own tables ("村长"): every centre record carries the claim table and the villager list in the game's order,
//   before and after;
// - how far a golem must go before it stops taking one of the village's golem places: a golem leaving the village's
//   golem list is recorded with where it was and how far from the village box.

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/Geometry.h"

namespace vv {

struct ClaimEntry {
    std::int64_t            villager = 0;
    std::optional<BlockPos> bed;
};

struct VillageState {
    BlockPos                  center;
    RealBox                   bounds;
    std::vector<ClaimEntry>   claims;    // claim table, in the game's iteration order
    std::vector<std::int64_t> villagers; // villager dwellers, in the game's iteration order
    std::vector<std::int64_t> golems;    // golem dwellers: the golem places in use
};

// Whose claimed bed is at the centre (same x and z, y within 1); empty when no bed is there.
std::optional<std::int64_t> bedOwnerAt(VillageState const& s, BlockPos const& center);

// 1-based place in the claim table or a dweller list; empty when absent.
std::optional<int> rankIn(std::vector<ClaimEntry> const& claims, std::int64_t villager);
std::optional<int> rankIn(std::vector<std::int64_t> const& ids, std::int64_t id);

// Distance from a point to the box; 0 inside.
double boxDistance(RealBox const& box, Vec3 const& p);

// "seen" (first look after loading, or a new village), "center" (the centre moved) or "gone". Empty when the centre
// stayed where it was.
std::optional<nlohmann::json>
centerRecord(std::uint64_t t, std::string const& village, VillageState const* before, VillageState const* after);

// Golems that joined or left the village's golem list since the last look. where(id): feet of a loaded, living golem.
std::vector<nlohmann::json> golemListRecords(
    std::uint64_t                                         t,
    std::string const&                                    village,
    VillageState const&                                   before,
    VillageState const&                                   after,
    std::function<std::optional<Vec3>(std::int64_t)> const& where
);

} // namespace vv
