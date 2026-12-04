#pragma once
// Numbers and text for the iron farm test sites (main tower counter, test village segments),
// ported from the workbench pack's tools/main.js (summarize, tLine, summary, centerVerdict).

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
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
