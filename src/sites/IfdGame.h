#pragma once
// The iron farm test sites in the game: "/ifd <name>", iron golem and cat spawns (handed over by GolemWatch), golem deaths,
// items dropped at R1 (polled), and the server tick for timers and the once-a-second work. The sites change the world only
// through vanilla commands, run as the player who last typed /ifd; results are saved per world next to the records
// (results.json, ifd.json, tests.jsonl).

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>

#include "core/Geometry.h"
#include "core/Records.h"

namespace vv::ifd {

class Game {
public:
    Game(std::filesystem::path dataDir, JsonlSink& sink);
    ~Game();

    void start(); // event listeners
    void stop();
    // A new iron golem or cat (from GolemWatch); handed to the sites at the next server tick.
    void onSpawn(std::int64_t id, std::string const& type, Vec3 const& feet);
    // Inside ServerCommandRegisterEvent: a local world is starting, so whatever the last one left is dropped.
    void registerCommands();

private:
    struct Impl;
    std::unique_ptr<Impl> mImpl;
};

} // namespace vv::ifd
