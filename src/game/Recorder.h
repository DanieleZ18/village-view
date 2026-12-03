#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>

#include "ll/api/event/ListenerBase.h"

#include "core/Geometry.h"
#include "core/Records.h"

class Actor;
class Level;

namespace vv {

// Record-only. Never changes game state or cancels anything:
// - claims.jsonl: claim changes, found by comparing every village's claim table once per server tick;
// - golems.jsonl: iron golem spawns, handed over by GolemWatch (the spawn event, or found by looking every tick).
class Recorder {
public:
    // onClaimsChanged runs on the server thread right after a change is recorded.
    Recorder(JsonlSink& sink, std::function<void()> onClaimsChanged = {});

    void start();
    void stop();
    void recordGolem(::Actor& golem, Vec3 const& feet, bool fromEvent);

private:
    using ClaimRow = std::array<std::optional<BlockPos>, 3>;

    // Villages load a few ticks after a world does; claims seen in this window are taken as the starting state.
    static constexpr int kSettleTicks = 40;

    JsonlSink&                                 mSink;
    std::function<void()>                      mOnClaimsChanged;
    ll::event::ListenerPtr                     mTickListener;
    std::optional<std::string>                 mWorld;
    ::Level const*                             mLevel  = nullptr;
    int                                        mSettle = 0;
    std::unordered_map<std::int64_t, ClaimRow> mClaims;
};

} // namespace vv
