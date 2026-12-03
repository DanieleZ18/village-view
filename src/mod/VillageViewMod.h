#pragma once

#include <memory>

#include "ll/api/event/ListenerBase.h"
#include "ll/api/mod/NativeMod.h"

#include "core/Records.h"
#include "game/GolemWatch.h"
#include "game/Recorder.h"
#include "game/VillageView.h"
#include "sites/IfdGame.h"

namespace village_view {

class VillageViewMod {
public:
    static VillageViewMod& getInstance();

    VillageViewMod() : mSelf(*ll::mod::NativeMod::current()) {}

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    bool load();
    bool enable();
    bool disable();

private:
    ll::mod::NativeMod&              mSelf;
    std::unique_ptr<vv::JsonlSink>   mSink;
    std::unique_ptr<vv::VillageView> mView;
    std::unique_ptr<vv::Recorder>    mRecorder;
    std::unique_ptr<vv::ifd::Game>   mIfd;
    std::unique_ptr<vv::GolemWatch>  mGolems;
    ll::event::ListenerPtr           mCommandListener;
};

} // namespace village_view
