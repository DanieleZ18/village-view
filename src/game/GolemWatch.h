#pragma once
// New iron golems and cats near the players. LeviLamina's SpawnedMobEvent does not fire for golems a village spawns
// or for /summon in 26.60 (the 12-02 in-game test had none), so every server tick the area around each player is
// looked through; what appears in a chunk watched long enough counts as new (core/AppearanceTracker). When the
// spawn event does fire it is taken too, with its exact position; each actor is reported once either way.
// Read-only: nothing is changed or cancelled.

#include <functional>
#include <string>
#include <vector>

#include "ll/api/event/ListenerBase.h"

#include "core/AppearanceTracker.h"
#include "core/Geometry.h"

class Actor;
class Level;

namespace vv {

class GolemWatch {
public:
    // type: "minecraft:iron_golem" or "minecraft:cat"; feet: where it spawned (event) or was first seen (looking).
    using Callback = std::function<void(::Actor& actor, std::string const& type, Vec3 const& feet, bool fromEvent)>;

    void subscribe(Callback callback) { mCallbacks.push_back(std::move(callback)); }
    void start();
    void stop();
    // A local world is starting (12-05 second trial): forget every actor seen so far. A new world with the same name could
    // otherwise keep the old world's ids, and a new golem whose id an old one had would never be reported.
    void restart();

private:
    void onTick(::Level& level);
    void report(::Actor& actor, std::string const& type, Vec3 const& feet, bool fromEvent);

    static constexpr int           kHorizontal = 96; // blocks around each player
    static constexpr int           kVertical   = 64;
    static constexpr std::uint64_t kSettle     = 100; // 5 s: actors in a chunk's entity data are loaded by then

    std::vector<Callback>  mCallbacks;
    ll::event::ListenerPtr mTickListener;
    ll::event::ListenerPtr mSpawnListener;
    ::Level const*         mLevel = nullptr;
    std::string            mWorld;
    AppearanceTracker      mTracker{kSettle};
};

} // namespace vv
