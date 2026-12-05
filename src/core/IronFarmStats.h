#pragma once
// Numbers and text for the iron farm test sites (main tower counter, test village segments),
// ported from the workbench pack's tools/main.js (summarize, tLine, summary, centerVerdict).

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/Geometry.h"

namespace vv::ifd {

// ---------- JS-style rounding and text ----------
long long   jsRound(double v);                      // Math.round: halves go up
double      round1(double v);                       // Math.round(v * 10) / 10
double      ticksToSec(std::uint64_t ticks);        // ticks -> seconds, one decimal
std::string fmtDur(double seconds);                 // "3 分 20 秒" / "45 秒"
double      avg(std::vector<double> const& values); // one decimal; 0 when empty

// Where in its block a spawn landed: 0 centre, 1 corner, 2 elsewhere (0.15 from the centre / both edges).
int spotKind(double x, double z);

// ---------- containers ----------
struct ContainerInfo {
    int         iron = 0, poppy = 0, size = 0;
    std::string sig; // slot contents, to spot the two halves of one large chest
};
struct ContainerRow {
    BlockPos      pos;
    ContainerInfo info;
};
struct ContainerSum {
    int iron = 0, poppy = 0, n = 0;
};
// Adjacent 54-slot containers with the same contents are one large chest read twice: counted once.
ContainerSum sumContainers(std::vector<ContainerRow> const& rows);

// ---------- test village segments ----------
struct Frac {
    int mid = 0, corner = 0, other = 0;
};

struct Segment {
    int                              n = 0;
    std::string                      label;
    std::uint64_t                    t0 = 0;
    std::optional<std::uint64_t>     t1;
    std::uint64_t                    paused  = 0; // ticks
    int                              spawned = 0, died = 0, outside = 0;
    std::vector<double>              killT; // seconds from spawn to death
    std::map<int, int>               rings; // blocks from the centre -> golems
    Frac                             frac;
    std::vector<std::pair<int, int>> cells; // (dx, dz) from the centre, at most 120
    std::uint64_t                    full = 0; // ticks with the golem cap used up
    int                              cap  = 0;
    bool                             real = true;
    int                              size = 19;
    bool                             wet  = true;
    std::optional<std::uint64_t>     firstT;
    std::string                      note;
    bool                             blocks = false;           // T9: the platform had the test blocks on it
    std::map<std::pair<int, int>, int> cols;                   // T9, T13: (dx, dz) column from the centre -> golems, any height
    std::map<int, int>               ys;                       // small village (12-05): feet block y -> golems
};

struct Result {
    std::string                      label;
    long long                        sec     = 0;
    int                              spawned = 0, died = 0, outside = 0;
    std::optional<double>            kill;
    std::map<int, int>               rings;
    Frac                             frac;
    std::optional<long long>         full; // percent of the time the cap was used up
    int                              cap    = 0;
    long long                        paused = 0; // seconds
    std::string                      note;
    std::vector<std::pair<int, int>> cells;
    int                              size = 19;
    bool                             wet  = true;
    std::string                      at; // "HH:MM" when it ended
    bool                             blocks = false;
    std::map<std::pair<int, int>, int> cols;
    std::map<int, int>               ys;
};

double      segSec(Segment const& s, std::uint64_t now);
Result      summarize(Segment const& s, std::uint64_t now, std::string at);
std::string tLine(Result const& r, int tx, int tz);
// The few words that tell segments apart in chat, from a segment label ("T5｜村民 10｜平台 …｜…"):
// "T5 15×15 不带水", "T4 30 个村民", "T7 拆了中心床", or for a manual segment "30 个村民" plus what differs from your tower.
std::string tHead(std::string const& label, int size, bool wet);
// One short chat line per segment: "T5 15×15 不带水：16 分 52 秒 25 只，每小时 89". The long tLine stays for the records.
std::string tLineShort(Result const& r);
// Is the centre on the centre bed's head (tx, tz)? From every 19x19 segment before T7.
std::string centerVerdict(std::vector<Result> const& results, int tx, int tz);

nlohmann::json toJson(Result const& r);
Result         resultFromJson(nlohmann::json const& j);

// ---------- T9: blocks that stop only their own cell, or the 8 around it too (12-04) ----------
struct BlockSpot {
    int kind = 0;
    int dx = 0, dz = 0; // from the centre
};
struct BlockRow {
    std::string        name;
    int                spots = 0, self = 0, near = 0; // self: the spots' own columns; near: the 8 around each, all spots summed
    double             selfExp = 0, nearExp = 0;      // what open ground's golems per cell gives for as many cells
    std::array<int, 9> grid{};                        // the 3x3 around the spots summed, north row first, west to east; [4] is self
};
struct BlockStats {
    int                   total = 0;                   // golems on a column of the 17x17 outside the hole
    int                   openCells = 0, openGolems = 0; // open ground: two or more cells from every real block (the blank spots too)
    double                perCell = 0;
    bool                  enough  = false;             // every kind's own cells expect kBlockEnough or more
    int                   more    = 0;                 // about how many more golems until enough
    std::vector<BlockRow> rows;
};
inline constexpr double kBlockEnough = 5; // a kind's own cells, all its spots together: at 5 expected, 0 by chance is under 1%
// cols: (dx, dz) from the centre -> golems. range: the spawn range from the centre (8); hole: the hole's half width (1).
BlockStats blockStats(
    std::map<std::pair<int, int>, int> const& cols,
    std::span<BlockSpot const>               spots,
    std::span<std::string_view const>        names,
    int                                      blank,
    int                                      range = 8,
    int                                      hole  = 1
);
std::vector<std::string> blockLines(BlockStats const& s, int segments);
nlohmann::json           toJson(BlockStats const& s);

// ---------- small village: T12 platform height, T13 floor material (12-05) ----------
// One short chat line per small village segment, from its label ("T12｜脚比床低 6 格" -> "T12 脚比床低 6 格"):
// "T12 脚比床低 6 格：12 分 0 秒 25 只，每小时 125，都在平台上" (or "，不在平台上 3 只").
std::string hLineShort(Result const& r);

struct FloorPatch {
    int kind = 0;
    int x1 = 0, z1 = 0, x2 = 0, z2 = 0; // from the centre, both ends included
};
struct FloorRow {
    std::string name;
    int         cells = 0, golems = 0;
    double      perCell  = 0; // golems per cell, one decimal
    double      expected = 0; // what the reference floor's golems per cell gives for as many cells
};
struct FloorStats {
    int                   total = 0, outside = 0; // golems on a patch's column; golems elsewhere
    double                refPerCell = 0;
    bool                  enough     = false; // every kind's cells expect kFloorEnough or more at the reference's rate
    int                   more       = 0;     // about how many more golems until enough
    std::vector<FloorRow> rows;
};
// A kind's cells at the reference floor's rate: at 40 expected, a floor half as fast (20) is more than 2 sigma off,
// and a floor where nothing spawns is beyond doubt. The line is ours (12-05), the user has not set it.
inline constexpr double kFloorEnough = 40;
// cols: (dx, dz) from the centre -> golems; ref: the kind every other one is compared with (stone bricks).
FloorStats floorStats(
    std::map<std::pair<int, int>, int> const& cols,
    std::span<FloorPatch const>               patches,
    std::span<std::string_view const>         names,
    int                                       ref
);
std::vector<std::string> floorLines(FloorStats const& s, int segments, int ref);
nlohmann::json           toJson(FloorStats const& s);

// ---------- main tower counter ----------
struct Counter {
    bool                                     on = false;
    std::optional<BlockPos>                  origin;
    std::uint64_t                            t0 = 0;
    std::optional<std::uint64_t>             tEnd;
    int                                      spawned = 0, died = 0, cats = 0;
    std::vector<std::pair<std::string, int>> causes; // in the order first seen
    std::optional<std::uint64_t>             first;
    std::map<int, int>                       ys; // feet block y -> golems
    std::optional<std::array<int, 4>>        box; // x min, x max, z min, z max of the spawn blocks
    int                                      baseIron = 0, basePoppy = 0, nowIron = 0, nowPoppy = 0;
};

std::uint64_t elapsedTicks(Counter const& c, std::uint64_t now);
void          addCause(Counter& c, std::string const& cause);
std::string   counterSummary(Counter const& c, std::uint64_t now);

} // namespace vv::ifd
