#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>

#include "ll/api/event/ListenerBase.h"

#include "core/Geometry.h"
#include "core/Records.h"

namespace vv {

// Record-only. Never changes game state or cancels anything:
// - claims.jsonl: claim changes, found by comparing every village's claim table once per server tick;
// - golems.jsonl: iron golem spawns, from LeviLamina's SpawnedMobEvent (fired after the spawn).
class Recorder {
public:
    explicit Recorder(JsonlSink& sink);

    void start();
    void stop();

private:
    using ClaimRow = std::array<std::optional<BlockPos>, 3>;

    JsonlSink&                               mSink;
    ll::event::ListenerPtr                   mTickListener;
    ll::event::ListenerPtr                   mSpawnListener;
    std::optional<std::string>               mWorld;
    bool                                     mPrimed = false;
    std::unordered_map<std::int64_t, ClaimRow> mClaims;
};

} // namespace vv
