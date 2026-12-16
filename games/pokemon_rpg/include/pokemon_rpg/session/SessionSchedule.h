#pragma once

#include "engine/ecs/SystemScheduler.h"
#include "pokemon_rpg/session/SessionContext.h"

namespace pokemon_rpg
{
using SessionScheduler = engine::SystemScheduler<SessionContext>;

// Registers every gameplay system in its stage, in frame order (ARCHITECTURE
// §5.3). Simulation runs in FixedUpdate with fixedDt; presentation uses the
// frame dt. The table is the only place the order is written down.
void buildSessionSchedule(SessionScheduler &scheduler);

// Logs order(stage) for every stage at DEBUG.
void logSessionSchedule(const SessionScheduler &scheduler);

} // namespace pokemon_rpg
