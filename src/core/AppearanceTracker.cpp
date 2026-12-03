#include "core/AppearanceTracker.h"

namespace vv {

std::int64_t AppearanceTracker::chunkKey(int dimension, int chunkX, int chunkZ) {
    auto x = static_cast<std::uint64_t>(static_cast<std::uint32_t>(chunkX) & 0x3FFFFFFu);
    auto z = static_cast<std::uint64_t>(static_cast<std::uint32_t>(chunkZ) & 0x3FFFFFFu);
    auto d = static_cast<std::uint64_t>(static_cast<std::uint32_t>(dimension) & 0xFFu);
    return static_cast<std::int64_t>((d << 52) | (x << 26) | z);
}

void AppearanceTracker::reset() {
    mNow = 0;
    mWatched.clear();
    mThisTick.clear();
    mKnown.clear();
}

void AppearanceTracker::startTick(std::uint64_t now) {
    mNow = now;
    mThisTick.clear();
}

void AppearanceTracker::watch(std::int64_t chunk) {
    auto it          = mWatched.find(chunk);
    mThisTick[chunk] = it == mWatched.end() ? mNow : it->second;
}

bool AppearanceTracker::firstSight(std::int64_t id, std::int64_t chunk) {
    if (!mKnown.insert(id).second) return false;
    auto it = mThisTick.find(chunk);
    return it != mThisTick.end() && mNow - it->second >= mSettle;
}

bool AppearanceTracker::remember(std::int64_t id) { return mKnown.insert(id).second; }

void AppearanceTracker::finishTick() { mWatched.swap(mThisTick); }

} // namespace vv
