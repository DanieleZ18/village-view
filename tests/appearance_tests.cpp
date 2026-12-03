// New golems and cats are found by looking every tick (SpawnedMobEvent does not fire for village golems in 26.60):
// what appears in a chunk watched long enough is new; what comes with a chunk or from outside the watched area is not.

#include "check.h"

#include "core/AppearanceTracker.h"

namespace {

using vv::AppearanceTracker;

constexpr std::int64_t A = 1, B = 2;

void tick(AppearanceTracker& t, std::uint64_t now, std::initializer_list<std::int64_t> chunks) {
    t.startTick(now);
    for (auto c : chunks) t.watch(c);
}

} // namespace

TEST_CASE("appearance: actors there when a chunk is first watched are loaded, not new") {
    AppearanceTracker t(100);
    tick(t, 1000, {A});
    CHECK(!t.firstSight(7, A)); // already there when the world loaded or the player arrived
    t.finishTick();
    for (std::uint64_t now = 1001; now < 1100; ++now) {
        tick(t, now, {A});
        t.finishTick();
    }
    tick(t, 1099, {A});
    CHECK(!t.firstSight(8, A)); // 99 ticks watched: still settling
    t.finishTick();
    tick(t, 1100, {A});
    CHECK(t.firstSight(9, A));  // 100 ticks watched: it appeared
    CHECK(!t.firstSight(9, A)); // counted once
    CHECK(!t.firstSight(7, A)); // the loaded one stays known
    t.finishTick();
}

TEST_CASE("appearance: a chunk that left the watched area settles again; spawn events are not counted twice") {
    AppearanceTracker t(100);
    for (std::uint64_t now = 0; now <= 200; ++now) {
        tick(t, now, {A, B});
        t.finishTick();
    }
    tick(t, 201, {A}); // B unloaded or out of the area for a tick
    t.finishTick();
    tick(t, 202, {A, B});
    CHECK(!t.firstSight(20, B)); // came back with B: not new
    CHECK(t.firstSight(21, A));  // A watched all along
    CHECK(!t.firstSight(22, AppearanceTracker::chunkKey(0, 5, 5))); // not a watched chunk
    CHECK(t.remember(23));       // the spawn event saw it first
    CHECK(!t.firstSight(23, A)); // so looking does not count it again
    CHECK(!t.remember(21));
    t.finishTick();
    t.reset();
    tick(t, 300, {A});
    CHECK(!t.firstSight(24, A)); // after a world change everything settles again
}

TEST_CASE("appearance: chunk keys keep dimensions and negative chunks apart") {
    CHECK(AppearanceTracker::chunkKey(0, -1, 0) != AppearanceTracker::chunkKey(0, 1, 0));
    CHECK(AppearanceTracker::chunkKey(0, 0, -1) != AppearanceTracker::chunkKey(0, 0, 1));
    CHECK(AppearanceTracker::chunkKey(1, 187, -10) != AppearanceTracker::chunkKey(0, 187, -10));
    CHECK(AppearanceTracker::chunkKey(0, 187, -10) == AppearanceTracker::chunkKey(0, 187, -10));
}
