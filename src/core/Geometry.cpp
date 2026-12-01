#include "core/Geometry.h"

#include <set>
#include <tuple>

namespace vv {

namespace {

std::vector<double> ticks(double a, double b, double step) {
    std::vector<double> out;
    for (double v = a; v < b; v += step) out.push_back(v);
    out.push_back(b);
    return out;
}

} // namespace

double dist2(Vec3 const& a, Vec3 const& b) {
    double dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}

bool inside(Vec3 const& p, RealBox const& b) {
    return p.x >= b.min.x && p.x <= b.max.x && p.y >= b.min.y && p.y <= b.max.y && p.z >= b.min.z && p.z <= b.max.z;
}

bool inBlockBox(BlockPos const& p, BlockBox const& b) {
    return p.x >= b.min.x && p.x <= b.max.x && p.y >= b.min.y && p.y <= b.max.y && p.z >= b.min.z && p.z <= b.max.z;
}

RealBox blockBoxToReal(BlockBox const& b) {
    return {
        {static_cast<double>(b.min.x), static_cast<double>(b.min.y), static_cast<double>(b.min.z)},
        {static_cast<double>(b.max.x + 1), static_cast<double>(b.max.y + 1), static_cast<double>(b.max.z + 1)},
    };
}

RealBox growBox(RealBox const& b, double d) {
    return {
        {b.min.x - d, b.min.y - d, b.min.z - d},
        {b.max.x + d, b.max.y + d, b.max.z + d},
    };
}

std::vector<Vec3> edgePoints(RealBox const& b, double step) {
    std::set<std::tuple<double, double, double>> seen;
    std::vector<Vec3>                            pts;
    auto add = [&](double x, double y, double z) {
        if (seen.insert({x, y, z}).second) pts.push_back({x, y, z});
    };
    for (double x : ticks(b.min.x, b.max.x, step))
        for (double y : {b.min.y, b.max.y})
            for (double z : {b.min.z, b.max.z}) add(x, y, z);
    for (double y : ticks(b.min.y, b.max.y, step))
        for (double x : {b.min.x, b.max.x})
            for (double z : {b.min.z, b.max.z}) add(x, y, z);
    for (double z : ticks(b.min.z, b.max.z, step))
        for (double x : {b.min.x, b.max.x})
            for (double y : {b.min.y, b.max.y}) add(x, y, z);
    return pts;
}

std::vector<Vec3> slicePoints(RealBox const& b, double y, double step) {
    if (y < b.min.y || y > b.max.y) return {};
    std::set<std::pair<double, double>> seen;
    std::vector<Vec3>                   pts;
    auto add = [&](double x, double z) {
        if (seen.insert({x, z}).second) pts.push_back({x, y, z});
    };
    for (double x : ticks(b.min.x, b.max.x, step)) {
        add(x, b.min.z);
        add(x, b.max.z);
    }
    for (double z : ticks(b.min.z, b.max.z, step)) {
        add(b.min.x, z);
        add(b.max.x, z);
    }
    return pts;
}

} // namespace vv
