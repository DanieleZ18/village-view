#pragma once
// The iron farm design test sites (workbench pack 1.3.2: tools/main.js plus the pack's functions), as plain C++:
// main tower counter, the R1-R3 comparison sites, the test village with its auto runs and gold maps.
// Added in the mod only: R4 (villager safety stand), T8 (how far a golem must go), R7 (trident killer, 12-04),
// T9 (which blocks also stop the 8 cells around them, 12-04), T10 (how far away another village stays apart, 12-05),
// the soul campfire for the test village and the long auto runs (12-05), the small village for T12 (platform height) and
// T13 (floor material, 12-05), T14 (villagers spread over the village, 12-09).
// The game is reached only through World: the mod implements it with LeviLamina (sites/IfdGame.cpp),
// the core tests with a small fake world. Building and changing the sites only runs vanilla commands.
// This folder is specific to one video and can be dropped as a whole.

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/Geometry.h"
#include "core/IronFarmStats.h"
#include "core/Snapshot.h"

namespace vv::ifd {

struct EntityRef {
    std::int64_t id = 0;
    Vec3         pos;
    std::string  type; // filled by monsters() only (12-06)
};

struct CenterBed {
    bool                    claimed = false; // a villager holds the bed at the head (or foot) cell
    std::optional<BlockPos> villageCenter;   // centre block of that villager's village (box centre, floored)
};

// A minecart with hopper: where it is and what it holds (R1's cart pits, 12-05).
struct CartInfo {
    Vec3          pos;
    ContainerInfo box; // box.size < 0: the contents could not be read
};

// An item entity: what it is and how many (R1 counts what each pit's golems dropped, 12-05 second trial).
struct Drop {
    std::int64_t id = 0;
    Vec3         pos;
    std::string  type; // "minecraft:iron_ingot"
    int          count = 0;
};

struct VillageGolems {
    RealBox                   bounds;
    std::vector<std::int64_t> golems; // the village's golem list: the golem places in use
};

class World {
public:
    virtual ~World() = default;

    [[nodiscard]] virtual std::uint64_t tick() const                   = 0;
    virtual void                        say(std::string const& text)    = 0; // one chat line to every player
    virtual bool                        run(std::string const& command) = 0; // vanilla command as the player; false on failure
    [[nodiscard]] virtual std::optional<Vec3> player() const            = 0; // the player's feet
    [[nodiscard]] virtual int                 timeOfDay() const         = 0; // 0..23999
    [[nodiscard]] virtual std::string         block(BlockPos const& p) const = 0; // "minecraft:bed"; empty when not loaded
    [[nodiscard]] virtual std::vector<BlockPos> containers(BlockBox const& box) const = 0; // chests, barrels, hoppers
    [[nodiscard]] virtual std::optional<ContainerInfo> container(BlockPos const& p) const = 0;
    // Each minecart with hopper within radius of center: where it is and what it holds (R1's cart pits, 12-05); read only.
    [[nodiscard]] virtual std::vector<CartInfo> carts(Vec3 const& center, double radius) const = 0;
    // Item entities within radius of center, with their stack (R1, 12-05 second trial); read only.
    [[nodiscard]] virtual std::vector<Drop> drops(Vec3 const& center, double radius) const = 0;
    [[nodiscard]] virtual std::vector<EntityRef>
                 entities(std::string_view type, Vec3 const& center, double radius) const = 0;
    virtual void remove(std::int64_t id)                                       = 0; // gone without dying or dropping
    // Every entity of the "monster" family (as /kill @e[family=monster] picks them) whose feet are in the box (12-06).
    [[nodiscard]] virtual std::vector<EntityRef> monsters(BlockBox const& box) const = 0;
    [[nodiscard]] virtual CenterBed centerBed(BlockPos const& head) const      = 0;
    [[nodiscard]] virtual std::optional<VillageGolems> villageAround(BlockPos const& p) const = 0; // village whose box holds p
    // Every village in the player's dimension: box, claimed and unclaimed POIs with their owners, dwellers (T10, 12-05).
    [[nodiscard]] virtual std::vector<VillageSnapshot> villages() const = 0;
    [[nodiscard]] virtual std::optional<nlohmann::json> load(std::string_view name) const = 0; // this world's <name>.json
    virtual void save(std::string_view name, nlohmann::json const& value)               = 0;
    virtual void append(std::string_view stream, nlohmann::json const& value)           = 0; // this world's <stream>.jsonl
    [[nodiscard]] virtual std::string clock() const                                     = 0; // "HH:MM"
    [[nodiscard]] virtual std::string today() const                                     = 0; // "YYYY-MM-DD"
};

class Sites {
public:
    explicit Sites(World& world);

    // "/ifd <name>"; source: feet of the player who typed it.
    void command(std::string const& name, std::optional<Vec3> source);

    void onGolemSpawn(std::int64_t id, Vec3 const& pos);
    void onGolemDie(std::int64_t id, std::string const& cause);
    void onCatSpawn(Vec3 const& pos);
    void onItemSpawn(Drop const& item); // a new item entity near R1
    void onTick(); // every server tick

    static constexpr int kPits = 8; // R1 pits (A..H, G and H added 12-05); checked against the site data in IfdLogic.cpp

    [[nodiscard]] bool watchesItems() const; // R1 golems around: item spawns are wanted
    [[nodiscard]] bool knows(std::int64_t id) const;

    static std::vector<std::string> const& names(); // every /ifd sub-command

private:
    struct Tag {
        std::string                  where; // main, R1A..R1H, "R3 3×3", "R3 4×4", T
        std::optional<std::uint64_t> t;
        std::optional<int>           seg;
        bool                         dropped = false; // R1: put in by r1_drop (12-05 second trial)
    };
    struct Cfg {
        std::string                  id;
        int                          vill = 0;
        std::string                  kill = "lava";
        bool                         wet  = true;
        int                          size = 19;
        bool                         instant     = false;
        bool                         breakCenter = false;
        std::optional<std::uint64_t> settle;
    };
    struct Auto {
        char                         which = 'a';
        std::vector<Cfg>             list;
        std::size_t                  i     = 0;
        int                          phase = 0; // 0 first, 1 settle, 2 run
        std::uint64_t                t     = 0;
        std::optional<std::uint64_t> away;
    };

    // small helpers
    void                  say(std::string const& text) { mW.say(text); }
    bool                  cmd(std::string const& c);
    int                   runAll(std::span<std::string_view const> list);
    void                  runQuiet(std::span<std::string_view const> list);
    void                  after(std::uint64_t ticks, std::function<void()> fn);
    std::optional<Vec3>   where(std::optional<Vec3> source) const;
    bool                  inZone(std::optional<Vec3> source, char const* zone) const;
    [[nodiscard]] std::uint64_t now() const { return mW.tick(); }

    // main tower counter
    bool inMain(Vec3 const& l) const;
    void scanBoxes();
    ContainerSum readBoxes() const;
    void countStart(std::optional<Vec3> src);
    void board(bool force);

    // R1, R3
    void r1Reset();
    void r1Drop(std::optional<Vec3> src);
    void r1Check();
    void r1SlideBuilt(); // 12-05: read back the slide pits' rails and carts after building
    void r1SlideSecond(); // once a second: is each slide cart still moving
    void r3Drop(std::optional<Vec3> src);
    void r3Report(bool timeout);
    void r3Status();
    // Tags the golems just summoned at `at` (feet at or above minY, never one already counted dead); returns how many.
    int  trackSummoned(Vec3 const& at, std::string const& where, double minY = -1e9, bool dropped = false);
    bool r1Alive(int pit); // a golem r1_drop put in this pit is still there (stale tags are dropped)

    // A village the sites lay out (the test village, the small village of 12-05): villager pods, beds with the centre bed
    // first. Putting villagers in, taking them out and reading the centre bed work the same for both.
    struct Layout; // defined in IfdLogic.cpp
    struct Fill {
        bool                  filling = false;
        int                   gen     = 0;     // bumped to drop villagers still waiting to be placed
        std::vector<int>      todo;            // pods still to fill, in order (12-05 second trial: one at a time)
        bool                  bedsDue = false; // the beds and the first villager's brewing stand are still to go down
        int                   first   = -1;    // the pod of the villager put in first (gets its brewing stand with the beds)
        int                   target  = 0;     // how many villagers the fill was asked for
        int                   failed  = 0;     // summons that failed
        bool                  away    = false; // "went away, stopped" said; waiting for the player to come back
        int                   tries   = 0;     // T14: which time the site has been built and the villagers put in
        int                   missed  = 0;     // T14: farmers that did not claim their own bed and composter in time
        std::function<void()> then;
    };
    static Layout const& testLayout();
    static Layout const& smallLayout();
    bool podHas(Layout const& v, int i) const;
    int  villagersIn(Layout const& v) const;
    void removeVillagersIn(Layout const& v, int n);
    void fillVillagers(Layout const& v, Fill& f, int n, std::optional<Vec3> src, std::function<void()> then);
    void placeBeds(Layout const& v);
    void reportCenterBed(Layout const& v);

    // test village
    int         tVillagers() const;
    std::string tLabel() const;
    void        removeVillagers(int n);
    void        tFill(int n, std::optional<Vec3> src);
    void        fillStep(Layout const& v, Fill& f, int gen); // 12-05 second trial: one villager, or wait for the player
    void        tWork();
    Segment     newSeg(std::string label);
    void        loadResults();
    void        saveResults();
    void        tStop(bool silent);
    void        tStart(std::optional<Vec3> src);
    void        tShow();
    void        clearGolems();
    void        tInstant(bool on);
    void        tReset();
    void        markGold(int x, int y, int z);

    // T9: which blocks also stop the 8 cells around them (12-04)
    void       tBlocks();
    void       blocksGone(); // the platform was laid again: the blocks are gone
    BlockStats blockReport(int* segments) const; // every T9 segment so far plus the running one

    // auto runs, gold maps
    bool centerBedThere() const;
    bool atStand(std::optional<Vec3> l) const;
    bool applyCfg(Cfg const& cfg);
    void autoStart(char which, std::optional<Vec3> src);
    void autoBegin();
    void autoFinish();
    void autoStop();
    void autoTick();
    void tMaps(std::optional<Vec3> src);

    // getting around
    void go(std::string const& zone, std::optional<Vec3> src);
    void back(std::optional<Vec3> src);

    // auto run length (12-05): 25 golems or 20 minutes a segment, or with t_long 100 or 80 minutes; kept in ifd.json
    void          loadLong();
    void          toggleLong();
    int           autoN() const;
    std::uint64_t autoMax() const;
    std::string   autoSpan() const; // "每段 25 只或 20 分钟"

    // T10: how far away another village stays apart (12-05)
    void t10Place(int dist, std::optional<Vec3> src);
    void t10Clear(std::optional<Vec3> src);
    void t10Second();
    void t10Report(char const* phase);

    // R7: trident killer (12-04)
    void r7Build();
    void r7Apply(int combo);
    void r7Watch(bool search);
    void r7Sample();
    void r7Verdict();
    void r7Fire(std::optional<Vec3> src);
    void r7FireReport();
    void r7Drop(std::optional<Vec3> src);
    void r7DropIn(int gen);
    std::string r7Faces(std::vector<int>* out) const; // the facing_direction each piston really has (testforblock)
    void r7Died(double took, std::string const& cause);
    void r7Check(std::optional<Vec3> src);
    int  r7Tridents() const;
    ContainerSum r7Boxes(bool* trident) const;

    // small village (12-05): T12 which layer the platform goes on, T13 what the floor is made of. Golems are always taken
    // away as they spawn. The auto runs follow t_long like the test village's; results are kept apart (hamlet.json).
    bool       atSmallStand(std::optional<Vec3> l) const;
    void       hReset();
    void       hLay(int what); // -1 nothing, 0..6 the T12 platform at kHFeet[what], 7 the T13 floor
    void       hClearGolems();
    void       hRead();
    void       hSpawn(std::int64_t id, Vec3 const& l);
    void       hLoad();
    void       hStop(bool silent);
    void       hAutoStart(char which, std::optional<Vec3> src);
    void       hAutoBegin();
    void       hAutoTick();
    void       hAutoStop();
    void       hShow();
    void       hMaps(std::optional<Vec3> src);
    FloorStats hFloorReport(int* segments) const; // every T13 segment so far plus the running one

    // T14 (12-09): villagers spread over the village. The centre bed alone under a 17x17 platform (golem feet 4 above the
    // bed, T12's "+4" layer), its villager in a cell 11 blocks east; nine farmers in four walled fields with their own beds
    // and composters, 14 to 29 blocks out (all inside the starting village box). Segment A as built; segment B with the east
    // field moved 40 to 48 blocks out (out of the starting box, well inside the merge line) and its farmers teleported along.
    // Golems go as they spawn and are counted by where they stood; every 10 seconds the village is read (centre, box, the
    // claim table's first villager, beds, work) and changes go to tests.jsonl. Babies are taken away (the village keeps 10).
    static Layout const& wideLayout();
    bool atWideStand(std::optional<Vec3> l) const;
    int  wMenIn() const; // villagers in the fields (the moved east field counted where it is)
    void wReset();
    void wFill(std::optional<Vec3> src);
    void wPlace();                   // one try: the cleric, then the beds, composters and farmers
    void wRestart(int gen);          // the next try, once the player is by the site
    void wRetry(std::string const& where);
    std::optional<std::string> wJump(); // where the centre went, if it left the centre bed or a farmer leads the table
    bool wClaimed(BlockPos const& p, int kind); // a villager of T14's village holds the bed (head) or job site at p
    void wPair(int gen, BlockPos bed, BlockPos job, int waited, std::function<void(bool)> then); // wait for both to be claimed
    void wFarPlace(int gen, std::size_t i);
    void wFarmers(int gen, std::size_t next);
    void wSample(bool talk);
    void wSpawn(std::int64_t id, Vec3 const& l);
    void wSecond();
    void wAutoStart(std::optional<Vec3> src);
    void wAutoTick();
    void wBegin(char which);
    void wEnd(std::string const& note);
    void wMove();
    void wLoad();
    void wShow();

    // R5: lightning rods one gap at a time (12-05 second trial)
    void r5Rod(std::optional<Vec3> src);
    void r5Read(int step, int gen);

    // T8: what makes a golem stop taking a golem place (12-03; 12-06 evening: the runway steps gave way to three holds).
    // A golem the test village spawned is caged at the runway's far end, and for 25 minutes of game time the village is
    // watched for its next golem: with 10 villagers there is one place, so a new golem means the held one no longer takes
    // it. where: 'f' caged, player on go_t8; 'o' caged, player on go_t8_out (the cage is out of simulation distance 12
    // from there).
    // 12-07: 'l' (late), the control for the two 12-06 results: the golem first stands in a pen by the village for 30
    // seconds on the list, then goes to the cage in one teleport. The nether portal hold was taken out the same day: the
    // user will test that in the farm they build by hand.
    // 'd' (drop): settles the same way, then the pen floor is taken away and the golem falls by itself into a glass box
    // data::kT8Drops blocks lower. Deepest first; the next, shallower one only if the deeper fall freed the place.
    void t8Hold(char where, std::optional<Vec3> src);
    void t8Capture(std::int64_t id, Vec3 const& at);
    void t8Begin();                    // the held golem is listed: put it in place, the 25 minutes start
    void t8Spawned(std::int64_t id);   // the village's next golem during a hold
    void t8End(char const* result);    // a hold is over: one tests.jsonl line, what to do next
    bool t8Tp(Vec3 const& to);         // the held golem to `to` (vanilla tp, nearest golem to where it was last seen)
    void t8Second();

    // 12-06: monsters spawning on the test village's and the small village's platforms are taken away once a second
    // (no drops), so they neither stand where golems would spawn nor pile up. On by default; /ifd mobs turns it off and on,
    // kept in ifd.json. The R sites are left alone (R4 summons a zombie, R5 makes a witch).
    void loadMobs();
    void toggleMobs();
    void clearMonsters();

    void second(); // once a second

    World& mW;

    Counter                                 mC;
    std::vector<BlockPos>                   mBoxes;
    std::unordered_map<std::int64_t, Tag>   mTags;
    std::map<std::string, int>              mBoardRows;
    bool                                    mBoardReady = false;

    int                                     mR1Died[kPits]{};
    int                                     mR1Dropped[kPits]{}; // 12-05 second trial: put in by r1_drop
    int                                     mR1Extra[kPits]{};   // died here but not put in by r1_drop
    int                                     mR1Again[kPits]{};   // a death reported again for a golem already counted
    int                                     mR1DropIron[kPits]{}, mR1DropPoppy[kPits]{}; // in the item entities that appeared
    std::unordered_map<std::int64_t, int>   mR1Dead; // golem -> pit, counted once
    std::vector<double>                     mR1Kt[kPits];
    std::vector<double>                     mR1Items[kPits];
    std::uint64_t                           mR1LastDeath = 0;
    struct SlideWatch {                                  // 12-05: the one minecart with hopper running in a slide pit
        std::optional<Vec3> pos;
        std::uint64_t       movedAt = 0;
        bool                told    = false; // "stopped" said for this stop
    };
    bool       mR1Built = false; // built by r1_build since the last r1_clear
    SlideWatch mR1Slide[kPits];

    int                                     mR3Round = 0;
    std::uint64_t                           mR3T0    = 0;
    std::vector<double>                     mR3Res3, mR3Res4;
    bool                                    mR3Reported = true;

    // test village (TS in main.js)
    bool                   mInstant = false;
    int                    mPlat    = 9;
    bool                   mWet     = true;
    std::string            mKill    = "lava";
    std::optional<Segment> mSeg;
    int                    mSegN = 0;
    std::vector<Result>    mResults;
    bool                   mLoaded   = false;
    Fill                   mTFill;
    bool                   mNotified = false;
    bool                   mSeen     = false;
    bool                   mBusy     = false;
    bool                   mBlocks   = false; // T9 blocks on the platform
    bool                   mBlocksTold = false; // "sample is enough" said once

    std::optional<Auto> mAuto;
    bool                mLong       = false;
    bool                mLongLoaded = false;
    bool                mMobs       = true;  // 12-06: clear monsters in the test village and the small village
    bool                mMobsLoaded = false;
    int                 mMobsGone   = 0;     // taken away since the world was opened

    // small village (12-05)
    struct HAuto {
        char                         which = 'a'; // a: T12 seven heights; b: T13 floor
        std::vector<int>             list;        // what to lay for each segment (see hLay)
        std::size_t                  i     = 0;
        int                          phase = 0; // 0 first, 1 settle, 2 run
        std::uint64_t                t     = 0;
        std::optional<std::uint64_t> away;
    };
    Fill                   mHFill;
    int                    mHLaid  = -1;    // what hLay put down last
    int                    mHSegOn = -1;    // what the running segment is measuring
    bool                   mHSeen  = false; // a golem spawned here since the small village was built
    std::optional<Segment> mHSeg;
    int                    mHSegN = 0;
    std::vector<Result>    mHResults;
    bool                   mHLoaded    = false;
    bool                   mHBusy      = false; // gold maps playing
    bool                   mHFloorTold = false; // "T13 sample is enough" said once
    std::optional<HAuto>   mHAuto;

    // T14 (12-09)
    struct WSeg {
        char                       which = 'a';
        std::uint64_t              t0 = 0, paused = 0;
        int                        spawned = 0, onPlat = 0;
        std::map<std::string, int> where;           // golems by where they stood: 平台, a field's name, 别处
        int                        centreMoves = 0; // the village centre read somewhere else than the read before
        int                        leadChanges = 0; // the claim table's first villager changed
        int                        reads = 0, onBed = 0; // village reads, and those with the centre on the centre bed
        std::optional<BlockPos>    centreAt;             // the centre at the last read
        int                        babies = 0;
        int                        told   = 0;      // golems off the platform said in chat (the first few only)
    };
    struct WAuto {
        int                          phase = 0; // 0 waiting for the first golem, 2 segment A, 3 B settling, 4 segment B
        std::uint64_t                t     = 0;
        std::optional<std::uint64_t> away;
        std::optional<std::uint64_t> settled; // B: the moved field claimed (or two minutes gone)
    };
    struct WLast {
        std::optional<BlockPos> centre;
        std::int64_t            lead = 0;
        std::string             key;
        std::uint64_t           at         = 0;
        bool                    farClaimed = false; // a bed or composter of the moved east field is claimed
    };
    Fill                        mWFill;
    bool                        mWSeen  = false; // a golem spawned here since T14 was built
    bool                        mWMoved = false; // the east field is out (segment B)
    bool                        mWMoveDone = false; // ... and its beds and composters are down and claimed, the spare beds back
    int                         mWFarOk    = 0;     // moved farmers that claimed a new bed and composter
    std::optional<WSeg>         mWSeg;
    std::optional<WAuto>        mWAuto;
    WLast                       mWLast;
    std::vector<nlohmann::json> mWResults;
    bool                        mWLoaded = false;

    struct T10 {
        int                            dist     = 0; // 0: none placed yet (a clear without a placement)
        std::uint64_t                  placedAt = 0;
        std::optional<std::uint64_t>   settledAt;    // the outpost villager holds a bed and the brewing stand is claimed
        bool                           told = false; // the reading after placing was said
        std::optional<VillageSnapshot> before;       // the test village just before the outpost went down
        std::optional<std::uint64_t>   clearedAt;
        bool                           clearTold = false;
    };
    std::optional<T10> mT10;

    struct T8 {
        std::int64_t                 id = 0;            // the held golem (0: none); kept between holds
        Vec3                         at;                // where it was last seen or put
        bool                         listed  = false;   // seen on the village's golem list since it was taken
        std::uint64_t                takenAt = 0;
        char                         where   = 0;       // a hold under way: 'f', 'o', 'l', 'd' (0: none)
        bool                         waiting = false;   // the hold waits for the village's next golem
        std::uint64_t                since   = 0;       // tick the 25 minutes began (0: not yet)
        std::optional<std::uint64_t> offAt;             // the held golem first read off the list during this hold
        bool                         away = false;      // the player left the stand during this hold
        std::optional<std::uint64_t> listedAt;          // 'l', 'd': on the list in the pen since
        int                          drop   = 0;        // 'd': which of data::kT8Drops is next
        bool                         landed = false;    // 'd': seen at the bottom
    };
    std::optional<T8> mT8;

    struct R5 {
        int  next = 0;     // which gap goes next (index into data::kR5Gaps)
        bool busy = false; // a strike is under way
        int  gen  = 0;
    };
    R5 mR5;

    struct R7 {
        int  gen   = 0;     // bumped on build and clear: timers from before are dropped
        int  combo = 0;     // piston and observer states in use: piston set combo / 2, observer set combo % 2
        bool wet   = false;
        struct Watch {
            std::uint64_t until  = 0;
            int           seen[4]{}; // times each piston head showed up in its cell
            bool          prev[4]{};
            int           out[4]{};     // 12-05: times a head showed up behind its piston (pushing outward)
            bool          prevOut[4]{};
            bool          search = false; // after building: no movement at all tries the next of the four combos
        };
        std::optional<Watch> watch;
        struct Golem {
            std::int64_t  id = 0;
            std::uint64_t t0 = 0;
            ContainerSum  base;
            bool          wet    = false;
            bool          dead   = false;
            bool          warned = false;
            bool          raised = false; // 12-05: "held up on a piston head" said once
        };
        std::optional<Golem> golem;
        bool                 firing   = false;
        bool                 dropping = false; // 12-05: clock stopped, golem being put on the pit floor
    };
    R7 mR7;

    std::multimap<std::uint64_t, std::function<void()>> mTimers;
    std::uint64_t                                       mNextSecond = 0;
};

} // namespace vv::ifd
