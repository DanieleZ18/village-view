#pragma once
// Tells actors that appear (spawned, summoned) from actors that only come into view (loaded with their chunk,
// or walked in from outside the watched area). LeviLamina 26.60's SpawnedMobEvent does not fire for golems a village
// spawns or for /summon, so new golems and cats are found by looking around the players every tick.
//
// Every tick: startTick(now), watch() each loaded chunk in the watched area, firstSight() each actor found, finishTick().
// An actor first seen in a chunk that has been watched without a break for settleTicks counts as new;
// one first seen anywhere else is only remembered. Every actor counts at most once.

#include <cstdint>
#include <unordered_map>
#include <unordered_set>

namespace vv {

class AppearanceTracker {
public:
    explicit AppearanceTracker(std::uint64_t settleTicks) : mSettle(settleTicks) {}

    static std::int64_t chunkKey(int dimension, int chunkX, int chunkZ);

    void reset();
    void startTick(std::uint64_t now);
    void watch(std::int64_t chunk);                       // loaded and inside the watched area this tick
    bool firstSight(std::int64_t id, std::int64_t chunk); // true: it appeared (count it); false: known, or loaded
    bool remember(std::int64_t id);                       // from a spawn event: true when it was not known yet
    void finishTick();                                    // chunks not watched this tick start over

private:
    std::uint64_t                                    mSettle;
    std::uint64_t                                    mNow = 0;
    std::unordered_map<std::int64_t, std::uint64_t>  mWatched; // chunk -> tick it has been watched since
    std::unordered_map<std::int64_t, std::uint64_t>  mThisTick;
    std::unordered_set<std::int64_t>                 mKnown;
};

} // namespace vv
