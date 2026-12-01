#pragma once

#include <string>

#include "core/Geometry.h"

namespace vv {

// The village box of a lone POI: 64 x 24 x 64 around it (32 / 12 / 32 each way). The game keeps the real box;
// this is only used by tests and the fallback note.
RealBox villageBox(BlockPos anchor);

// Box centre rounded down to a block (workbench test #24).
BlockPos boxCenterBlock(RealBox const& box);

// Iron golem spawn range 17 x 13 x 17 around the box centre, feet positions, both ends inclusive (#6, #24).
BlockBox spawnBox(RealBox const& box);

// Players must be within the box grown by simulation distance x 8 (#31).
RealBox activationBox(RealBox const& box, int simDistance);

struct GolemRecord {
    int         ring = 0; // max(|dx|, |dz|) of the block under the feet from the centre
    std::string spot;     // "正中" / "角上" / "别处", same thresholds as the iron farm design pack
    int         cap  = 0; // villagers / 10 (#27)
    int         used = 0; // iron golems already counted by the village
};

GolemRecord golemRecord(BlockPos center, Vec3 spawnPos, int villagers, int golemsInVillage);

} // namespace vv
