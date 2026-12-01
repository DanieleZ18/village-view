#include "core/VillageFormula.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace vv {

RealBox villageBox(BlockPos a) {
    return {
        {static_cast<double>(a.x - 32), static_cast<double>(a.y - 12), static_cast<double>(a.z - 32)},
        {static_cast<double>(a.x + 32), static_cast<double>(a.y + 12), static_cast<double>(a.z + 32)},
    };
}

BlockPos boxCenterBlock(RealBox const& b) {
    return {
        static_cast<int>(std::floor((b.min.x + b.max.x) / 2)),
        static_cast<int>(std::floor((b.min.y + b.max.y) / 2)),
        static_cast<int>(std::floor((b.min.z + b.max.z) / 2)),
    };
}

BlockBox spawnBox(RealBox const& b) {
    auto c = boxCenterBlock(b);
    return {
        {c.x - 8, c.y - 6, c.z - 8},
        {c.x + 8, c.y + 6, c.z + 8},
    };
}

RealBox activationBox(RealBox const& b, int simDistance) { return growBox(b, 8.0 * simDistance); }

GolemRecord golemRecord(BlockPos center, Vec3 spawnPos, int villagers, int golemsInVillage) {
    GolemRecord r;
    int         bx = static_cast<int>(std::floor(spawnPos.x));
    int         bz = static_cast<int>(std::floor(spawnPos.z));
    r.ring         = std::max(std::abs(bx - center.x), std::abs(bz - center.z));
    double fx      = spawnPos.x - std::floor(spawnPos.x);
    double fz      = spawnPos.z - std::floor(spawnPos.z);
    if (std::abs(fx - 0.5) < 0.15 && std::abs(fz - 0.5) < 0.15) {
        r.spot = "正中";
    } else if (std::min(fx, 1 - fx) < 0.15 && std::min(fz, 1 - fz) < 0.15) {
        r.spot = "角上";
    } else {
        r.spot = "别处";
    }
    r.cap  = villagers / 10;
    r.used = golemsInVillage;
    return r;
}

} // namespace vv
