#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "ll/api/event/ListenerBase.h"

#include "core/Geometry.h"
#include "core/Snapshot.h"
#include "core/VillageStatus.h"

class Dimension;
class Level;
class Player;

namespace vv {

struct ViewToggles {
    bool box = true, spawn = true, active = false, grid = false, golems = true, bar = true;
};

// Shows the village nearest to each player, read from the game: box (green), centre line (white),
// spawn range (orange), activation range (blue), spawnable cells (sparks), golem spawns (red), action bar.
// Display only; nothing in the world is changed.
class VillageView {
public:
    explicit VillageView(std::filesystem::path stateFile);

    void start();
    void stop();

    void                setEnabled(bool on);
    [[nodiscard]] bool  enabled() const { return mEnabled; }
    std::optional<bool> toggle(std::string const& name); // new state; empty for an unknown name
    void                setAll(bool on);
    void                setSimDistance(int distance);
    void                setSpeed(int times) { mSpeed = times; } // shown on the action bar when not 1 (set by /vv speed)
    [[nodiscard]] int   speed() const { return mSpeed; }
    // Fast-forward: back to speed 1 once this many game ticks have passed (0 = no end). Set together with setSpeed.
    void                setSkipTicks(std::uint64_t ticks) { mSkipLeft = ticks, mSkipFrom = 0; }
    [[nodiscard]] int   simDistance() const { return mSim; }
    std::size_t         clearGolems();
    void                addGolem(Vec3 const& feet); // a golem spawn (from GolemWatch), drawn red
    void                markDirty();

    std::vector<std::string> info(::Player& player);

private:
    struct Frame {
        std::optional<VillageSnapshot> village;
        VillageStats                   stats;
        Conditions                     cond;
        BlockPos                       center;
        BlockBox                       spawn;
        RealBox                        active;
        bool                           activated = false;
    };

    Frame frameFor(::Level& level, ::Player& player) const;
    void  onTick(::Level& level);
    void  draw(::Level& level, ::Player& player, Frame const& frame);
    void  updateGrid(::Dimension& dimension, BlockBox const& spawn);
    void  save() const;
    void  load();

    std::filesystem::path   mStateFile;
    ll::event::ListenerPtr  mTickListener;
    bool                    mEnabled = false;
    int                     mSim     = 4;
    int                     mSpeed   = 1; // game speed, not saved: every world starts at 1
    std::uint64_t           mSkipLeft = 0; // game ticks to fast-forward; 0 = none
    std::uint64_t           mSkipFrom = 0; // tick the fast-forward started at (0 = not started yet)
    std::chrono::steady_clock::time_point mRateAt{};    // measured speed: ticks counted over the last real second
    std::uint64_t           mRateTicks = 0;
    double                  mRate      = 1; // what the game really reaches (the machine may not keep up)
    ViewToggles             mToggles;
    bool                    mDirty     = true;
    bool                    mGridDirty = true;
    std::uint64_t           mTicks     = 0;
    std::optional<BlockBox> mGridBox;
    std::vector<BlockPos>   mGrid;
    std::uint64_t           mGridTick = 0;
    std::deque<BlockPos>    mGolems;
};

} // namespace vv
