#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/Geometry.h"

namespace vv {

struct BlockInfo {
    std::string                typeId;
    bool                       isAir    = false;
    bool                       isLiquid = false;
    std::optional<std::string> verticalHalf; // "top" / "bottom" for slabs
    bool                       upsideDown = false;
    bool                       openBit    = false;
};

// Returns the block at (x, y, z); empty when its chunk is not loaded.
using BlockReader = std::function<std::optional<BlockInfo>(int x, int y, int z)>;

// Rules ported from village-view 1.1.0 (model.js), workbench iron farm tests #8, #9, #10, #12, #28, #30.
// A null info means "not loaded".
bool isValidSpawnFloor(BlockInfo const* info);
bool isPassableHeadspace(BlockInfo const* info);
bool isBlockingNeighbor(BlockInfo const* info);

// Top-most spawnable feet position of column (x, z) between y0 and y1, if any.
std::optional<BlockPos> findColumnSpawnableSpot(int x, int z, int y0, int y1, BlockReader const& read);
std::vector<BlockPos>   findSpawnableSpots(BlockBox const& box, BlockReader const& read);

struct StateFlags {
    std::optional<std::string> verticalHalf;
    bool                       upsideDown = false;
    bool                       openBit    = false;
    std::optional<bool>        headPiece;
};

// Reads the few block states the rules need from a block's serialization id written as SNBT.
StateFlags parseStateFlags(std::string_view snbt);

} // namespace vv
