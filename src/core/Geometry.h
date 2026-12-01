#pragma once

namespace vv {

struct BlockPos {
    int x = 0, y = 0, z = 0;
    friend bool operator==(BlockPos const&, BlockPos const&) = default;
};

struct Vec3 {
    double x = 0, y = 0, z = 0;
    friend bool operator==(Vec3 const&, Vec3 const&) = default;
};

// Both ends inclusive.
struct BlockBox {
    BlockPos min, max;
    friend bool operator==(BlockBox const&, BlockBox const&) = default;
};

struct RealBox {
    Vec3 min, max;
    friend bool operator==(RealBox const&, RealBox const&) = default;
};

} // namespace vv
