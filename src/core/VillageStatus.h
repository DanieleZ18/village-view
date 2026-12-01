#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/Geometry.h"
#include "core/Snapshot.h"

namespace vv {

inline constexpr int           kNitwitVariant = 14;      // villager_v2 variant of the nitwit
inline constexpr std::uint64_t kDayTicks      = 24000;   // "worked in the last day" window

struct VillageStats {
    int beds = 0, bedsClaimed = 0, jobsites = 0, jobsitesClaimed = 0, meetings = 0;
    int adults = 0, babies = 0, nitwits = 0, employed = 0, worked = 0, unloaded = 0;
    int defenders = 0; // iron golems the village counts (DwellingDefender)
};

// Babies are not counted as villagers (#34); nitwits are, but never work (#35).
// "worked" = the village's own work timestamp is less than a day old.
VillageStats villageStats(VillageSnapshot const& village, std::uint64_t nowTick);

struct Conditions {
    bool                     hasBeds = false, hasAdults = false, notOverBeds = false, workRatio = false, allOk = false;
    std::vector<std::string> missing;
};

// Iron golem conditions as in village-view 1.1.0 (#1, #2, #3), with the real work record instead of "has a job".
Conditions evaluateConditions(VillageStats const& stats);

std::string formatActionBar(VillageStats const& stats, Conditions const& cond, bool activated, int spawnable);

struct InfoInput {
    VillageSnapshot const*       village = nullptr;
    VillageStats                 stats;
    Conditions                   cond;
    BlockPos                     center;
    BlockBox                     spawn;
    RealBox                      active;
    bool                         activated  = false;
    int                          simDistance = 4;
    int                          spawnable   = 0;
    std::vector<BlockPos>        recentGolems;
};

std::vector<std::string> formatInfo(InfoInput const& in);

} // namespace vv
