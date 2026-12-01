#pragma once

#include "core/Records.h"

namespace vv {

// Registers /vv on the server side of a local world. Call from a ServerCommandRegisterEvent listener.
void registerServerCommands(JsonlSink& sink);

} // namespace vv
