#pragma once

#include <cstdint>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/Snapshot.h"

class Actor;
class Dimension;
class Level;

namespace vv {

// Reads every village the dimension's village manager holds. Read-only; empty when there is no manager.
std::vector<VillageSnapshot> readVillages(::Dimension& dimension, ::Level& level);

// The villager's current trade table, read from its tradeable component without generating anything.
// null: no tradeable component; empty array under "recipes": offers not generated yet.
nlohmann::json readTrades(::Actor& villager);

// Current game tick of the level.
std::uint64_t currentTick(::Level& level);

nlohmann::json toJson(VillageSnapshot const& s);

} // namespace vv
