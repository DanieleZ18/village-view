#pragma once

#include <vector>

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

double dist2(Vec3 const& a, Vec3 const& b);
bool   inside(Vec3 const& p, RealBox const& box);
bool   inBlockBox(BlockPos const& p, BlockBox const& box);

// Real box that covers every block of the block box (max corner + 1).
RealBox blockBoxToReal(BlockBox const& box);
RealBox growBox(RealBox const& box, double d);

// Points every `step` along the 12 edges, corners included, no duplicates.
std::vector<Vec3> edgePoints(RealBox const& box, double step);

// Points every `step` along the 4 edges of the horizontal slice at height y; empty when y is outside the box.
std::vector<Vec3> slicePoints(RealBox const& box, double y, double step);

} // namespace vv
