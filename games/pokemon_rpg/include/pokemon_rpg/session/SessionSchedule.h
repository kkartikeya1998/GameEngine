#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "engine/ecs/SystemScheduler.h"
#include "pokemon_rpg/session/SessionContext.h"

namespace pokemon_rpg
{
using SessionScheduler = engine::SystemScheduler<SessionContext>;

// When a system runs (D184). BattleDirector::isRunning() decides, asked anew at
// each system: when a battle ends in the middle of a step, the rest of that step
// is exploration's.
enum class SystemGroup : std::uint8_t
{
    World,       // always
    Battle,      // while a battle runs
    Exploration, // while none does
};

struct SessionSystem
{
    std::string name; // as in the scheduler
    SystemGroup group = SystemGroup::World;
};

// Registers every gameplay system in its stage, in frame order (ARCHITECTURE
// §5.3). Simulation runs in FixedUpdate with fixedDt; presentation uses the
// frame dt. The table is the only place the order and the groups are written
// down. Returns every system with its group, in the order of the table.
std::vector<SessionSystem> buildSessionSchedule(SessionScheduler &scheduler);

// Logs order(stage) for every stage, then which of `systems` don't always run, at DEBUG.
void logSessionSchedule(const SessionScheduler &scheduler, const std::vector<SessionSystem> &systems);

} // namespace pokemon_rpg
