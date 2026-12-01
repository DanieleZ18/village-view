#pragma once

#include <optional>

#include "core/Geometry.h"
#include "core/SpawnRules.h"

class BlockSource;

namespace vv {

// Reads one block for the spawn rules; empty when its chunk is not loaded.
std::optional<BlockInfo> readBlockInfo(::BlockSource& region, int x, int y, int z);

// For a bed block: true = head (pillow), false = foot; empty when it is not a bed or not loaded.
std::optional<bool> bedHeadAt(::BlockSource& region, BlockPos pos);

} // namespace vv
