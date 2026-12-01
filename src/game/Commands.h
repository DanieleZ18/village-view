#pragma once

#include "core/Records.h"
#include "game/VillageView.h"

namespace vv {

// Registers /vv on the server side of a local world. Call from a ServerCommandRegisterEvent listener.
void registerServerCommands(JsonlSink& sink, VillageView& view);

} // namespace vv
