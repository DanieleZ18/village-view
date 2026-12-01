#include "mod/VillageViewMod.h"

#include "ll/api/mod/RegisterHelper.h"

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
    getSelf().getLogger().debug("Enabling...");
    return true;
}

bool VillageViewMod::disable() {
    getSelf().getLogger().debug("Disabling...");
    return true;
}

} // namespace village_view

LL_REGISTER_MOD(village_view::VillageViewMod, village_view::VillageViewMod::getInstance());
