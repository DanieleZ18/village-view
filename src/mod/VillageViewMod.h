#pragma once

#include "ll/api/mod/NativeMod.h"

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
    ll::mod::NativeMod& mSelf;
};

} // namespace village_view
