#include "core/SpawnRules.h"

#include <algorithm>
#include <cctype>

#include "core/SpawnBlockLists.h"

namespace vv {

namespace {

template <std::size_t N>
bool listHas(std::string_view const (&list)[N], std::string_view id) {
    return std::find(std::begin(list), std::end(list), id) != std::end(list);
}

std::string_view stripNs(std::string_view id) { return id.starts_with("minecraft:") ? id.substr(10) : id; }

template <std::size_t N>
bool hasAnySuffix(std::string_view id, std::string_view const (&suffixes)[N]) {
    auto s = stripNs(id);
    for (auto suf : suffixes) {
        if (s == suf || s.ends_with(suf)) return true;
    }
    return false;
}

bool isWater(std::string_view id) { return id == "minecraft:water" || id == "minecraft:flowing_water"; }
bool isLava(std::string_view id) { return id == "minecraft:lava" || id == "minecraft:flowing_lava"; }

BlockInfo const* ptr(std::optional<BlockInfo> const& o) { return o ? &*o : nullptr; }

// Value token after a key ("key":value / key: value), quotes stripped.
std::optional<std::string> valueOf(std::string_view s, std::string_view key) {
    std::string quoted = "\"" + std::string(key) + "\"";
    auto        at     = s.find(quoted);
    std::size_t next   = std::string_view::npos;
    if (at != std::string_view::npos) {
        next = at + quoted.size();
    } else {
        at = s.find(key);
        if (at == std::string_view::npos) return std::nullopt;
        next = at + key.size();
    }
    while (next < s.size() && (std::isspace(static_cast<unsigned char>(s[next])) || s[next] == ':')) ++next;
    if (next >= s.size()) return std::nullopt;
    if (s[next] == '"') {
        auto end = s.find('"', next + 1);
        if (end == std::string_view::npos) return std::nullopt;
        return std::string(s.substr(next + 1, end - next - 1));
    }
    auto end = next;
    while (end < s.size() && s[end] != ',' && s[end] != '}' && !std::isspace(static_cast<unsigned char>(s[end]))) ++end;
    return std::string(s.substr(next, end - next));
}

std::optional<bool> flagOf(std::string_view s, std::string_view key) {
    auto v = valueOf(s, key);
    if (!v) return std::nullopt;
    return *v == "1b" || *v == "1B" || *v == "1" || *v == "true";
}

} // namespace

bool isValidSpawnFloor(BlockInfo const* info) {
    if (!info || info->isAir || info->isLiquid) return false;
    std::string_view id = info->typeId;
    if (id.empty() || listHas(spawn_lists::kNonFloorExact, id)) return false;
    if (id.find("slab") != std::string_view::npos) {
        if (id.find("double_") != std::string_view::npos) return true;
        return info->verticalHalf == "top";
    }
    if (id.ends_with("_stairs") || id.ends_with("_stair")) return info->upsideDown;
    if (hasAnySuffix(id, spawn_lists::kNonFloorSuffixes)) return false;
    return true;
}

bool isPassableHeadspace(BlockInfo const* info) {
    if (!info) return false;
    if (info->isAir) return true;
    std::string_view id = info->typeId;
    if (id.empty()) return false;
    if (isWater(id)) return true;
    if (isLava(id)) return false;
    if (listHas(spawn_lists::kPassableExact, id)) return true;
    if (hasAnySuffix(id, spawn_lists::kPassableSuffixes)) return true;
    if (id.ends_with("_fence_gate") && info->openBit) return true;
    return false;
}

bool isBlockingNeighbor(BlockInfo const* info) {
    if (!info || info->isAir) return false;
    if (info->typeId.empty()) return false;
    if (info->typeId == "minecraft:snow_layer") return false;
    // Nether portal: golems spawn right beside it but not inside it (recording 12-07: 7 portal rows two cells apart,
    // every free cell touches a portal, 102 golems spawned there and none in a portal row).
    if (info->typeId == "minecraft:portal") return false;
    return !isPassableHeadspace(info);
}

std::optional<BlockPos> findColumnSpawnableSpot(int x, int z, int y0, int y1, BlockReader const& read) {
    for (int y = y1; y >= y0; --y) {
        auto below = read(x, y - 1, z);
        auto feet  = read(x, y, z);
        if (!below || !feet) continue;
        if (isValidSpawnFloor(&*below) && isPassableHeadspace(&*feet)) {
            auto head1 = read(x, y + 1, z);
            auto head2 = read(x, y + 2, z);
            if (!isPassableHeadspace(ptr(head1)) || !isPassableHeadspace(ptr(head2))) return std::nullopt;
            for (int dx = -1; dx <= 1; ++dx) {
                for (int dz = -1; dz <= 1; ++dz) {
                    if (dx == 0 && dz == 0) continue;
                    for (int dy = 0; dy <= 2; ++dy) {
                        auto nb = read(x + dx, y + dy, z + dz);
                        if (isBlockingNeighbor(ptr(nb))) return std::nullopt;
                    }
                }
            }
            return BlockPos{x, y, z};
        }
        if (feet->typeId == "minecraft:snow_layer" && isValidSpawnFloor(&*below)) return std::nullopt;
    }
    return std::nullopt;
}

std::vector<BlockPos> findSpawnableSpots(BlockBox const& box, BlockReader const& read) {
    std::vector<BlockPos> spots;
    for (int x = box.min.x; x <= box.max.x; ++x) {
        for (int z = box.min.z; z <= box.max.z; ++z) {
            if (auto spot = findColumnSpawnableSpot(x, z, box.min.y, box.max.y, read)) spots.push_back(*spot);
        }
    }
    return spots;
}

StateFlags parseStateFlags(std::string_view snbt) {
    StateFlags f;
    f.verticalHalf = valueOf(snbt, "minecraft:vertical_half");
    f.upsideDown   = flagOf(snbt, "upside_down_bit").value_or(false);
    f.openBit      = flagOf(snbt, "open_bit").value_or(false);
    f.headPiece    = flagOf(snbt, "head_piece_bit");
    return f;
}

} // namespace vv
