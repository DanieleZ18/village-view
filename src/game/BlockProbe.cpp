#include "game/BlockProbe.h"

#include <string_view>

#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/Tag.h"
#include "mc/world/level/BlockPos.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"

namespace vv {

namespace {

bool isLiquidName(std::string_view id) {
    return id == "minecraft:water" || id == "minecraft:flowing_water" || id == "minecraft:lava" || id == "minecraft:flowing_lava";
}

bool needsStates(std::string_view id) {
    return id.find("slab") != std::string_view::npos || id.ends_with("_stairs") || id.ends_with("_stair")
        || id.ends_with("_fence_gate") || id == "minecraft:bed";
}

std::string snbtOf(::Block const& block) { return block.mSerializationId.get().toSnbt(SnbtFormat::ForceQuote, 0); }

} // namespace

std::optional<BlockInfo> readBlockInfo(::BlockSource& region, int x, int y, int z) {
    ::BlockPos pos{x, y, z};
    if (!region.hasChunksAt(pos, 0, false)) return std::nullopt;
    auto const& block = region.getBlock(pos);
    BlockInfo   info;
    info.typeId   = block.getTypeName();
    info.isAir    = block.isAir();
    info.isLiquid = isLiquidName(info.typeId);
    if (needsStates(info.typeId)) {
        auto flags        = parseStateFlags(snbtOf(block));
        info.verticalHalf = flags.verticalHalf;
        info.upsideDown   = flags.upsideDown;
        info.openBit      = flags.openBit;
    }
    return info;
}

std::optional<bool> bedHeadAt(::BlockSource& region, BlockPos p) {
    ::BlockPos pos{p.x, p.y, p.z};
    if (!region.hasChunksAt(pos, 0, false)) return std::nullopt;
    auto const& block = region.getBlock(pos);
    if (block.getTypeName() != "minecraft:bed") return std::nullopt;
    return parseStateFlags(snbtOf(block)).headPiece;
}

} // namespace vv
