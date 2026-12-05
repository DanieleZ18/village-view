#include "mod/VillageViewMod.h"

#include <string>

#include "ll/api/event/EventBus.h"
#include "ll/api/event/command/ServerCommandRegisterEvent.h"
#include "ll/api/mod/RegisterHelper.h"
#include "ll/api/service/Bedrock.h"

#include "mc/legacy/ActorUniqueID.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"

#include "game/Commands.h"

namespace village_view {

VillageViewMod& VillageViewMod::getInstance() {
    static VillageViewMod instance;
    return instance;
}

bool VillageViewMod::load() {
    getSelf().getLogger().info("village-view loaded");
    return true;
}

bool VillageViewMod::enable() {
    mSink = std::make_unique<vv::JsonlSink>(getSelf().getDataDir(), [this](std::string const& stream) {
        getSelf().getLogger().warn("记录写不进：{}", stream);
        if (auto level = ll::service::getLevel()) {
            level->forEachPlayer([&](::Player& player) {
                player.sendMessage("[village-view] 记录写不进：" + stream);
                return true;
            });
        }
    });

    mView = std::make_unique<vv::VillageView>(getSelf().getDataDir() / "view.json");
    mView->start();

    mRecorder = std::make_unique<vv::Recorder>(*mSink, [this] { mView->markDirty(); });
    mRecorder->start();

    // The iron farm design test sites (/ifd), in place of the workbench's behaviour pack.
    mIfd = std::make_unique<vv::ifd::Game>(getSelf().getDataDir(), *mSink);
    mIfd->start();

    // New iron golems and cats: golems.jsonl, the red spawn marks and the test sites all take them from here.
    mGolems = std::make_unique<vv::GolemWatch>();
    mGolems->subscribe([this](::Actor& actor, std::string const& type, vv::Vec3 const& feet, bool fromEvent) {
        if (type == "minecraft:iron_golem") {
            mRecorder->recordGolem(actor, feet, fromEvent);
            mView->addGolem(feet);
        }
        mIfd->onSpawn(actor.getOrCreateUniqueID().rawID, type, feet);
    });
    mGolems->start();

    // On the client, mods are enabled at the main menu, before any local world exists;
    // server commands have to be registered each time a local world sets up its commands.
    mCommandListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::command::ServerCommandRegisterEvent>(
        [this](ll::event::command::ServerCommandRegisterEvent&) {
            vv::registerServerCommands(*mSink, *mView);
            mIfd->registerCommands();
            mGolems->restart(); // a world is starting: ids seen in the last one mean nothing here
        }
    );
    return true;
}

bool VillageViewMod::disable() {
    if (mCommandListener) ll::event::EventBus::getInstance().removeListener(mCommandListener);
    mCommandListener.reset();
    if (mGolems) mGolems->stop();
    if (mIfd) mIfd->stop();
    if (mRecorder) mRecorder->stop();
    if (mView) mView->stop();
    return true;
}

} // namespace village_view

LL_REGISTER_MOD(village_view::VillageViewMod, village_view::VillageViewMod::getInstance());
