#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/Geometry.h"

namespace vv {

// Same order as the game's POIType: Bed = 0, MeetingArea = 1, Jobsite = 2.
enum class PoiKind : int { Bed = 0, MeetingArea = 1, Jobsite = 2 };

struct PoiInfo {
    BlockPos                    pos;
    int                         kind = -1;
    std::string                 name;
    std::optional<std::int64_t> ownerId; // villager that claimed it; empty = unclaimed
    std::uint64_t               owners   = 0;
    std::uint64_t               capacity = 0;
};

// Same order as the game's DwellerRole.
enum class DwellerRole : int { Inhabitant = 0, Defender = 1, Hostile = 2, Passive = 3 };

struct VillagerInfo {
    std::int64_t                 id     = 0;
    int                          role   = -1;    // DwellerRole; -1 = only seen in the claim table
    bool                         loaded = false; // found in the level when read
    Vec3                         pos;
    std::string                  type;
    int                          variant = -1; // profession index of villager_v2
    bool                         baby    = false;
    std::optional<int>           scheduleIndex;
    std::optional<std::uint64_t> lastWorkTick;
    std::optional<BlockPos>      bed, meeting, jobsite;
};

struct VillageSnapshot {
    std::string               id;
    RealBox                   bounds;
    std::vector<PoiInfo>      pois;
    std::vector<VillagerInfo> villagers;
};

} // namespace vv
