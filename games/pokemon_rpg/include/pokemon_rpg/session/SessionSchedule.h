#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "engine/ecs/SystemScheduler.h"
#include "pokemon_rpg/session/SessionContext.h"

namespace pokemon_rpg
{
using SessionScheduler = engine::SystemScheduler<SessionContext>;

// The modes a system runs in, a set (D198). A frame is in exactly one: Overlay if
// SessionContext::underOverlay says so, else Battle while BattleDirector::isRunning(),
// else Exploration. Asked anew at each system: when a battle ends in the middle of
// a step, the rest of that step is exploration's (D184).
enum class RunsIn : std::uint8_t
{
    Exploration = 1,
    Battle = 2,
    Overlay = 4, // a frame without a tick: GameSession::tickUnderOverlay
    World = Exploration | Battle,
};

constexpr RunsIn operator|(RunsIn a, RunsIn b)
{
    return static_cast<RunsIn>(static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
}

// Whether `mode`, a single one, is in `set`.
constexpr bool contains(RunsIn set, RunsIn mode)
{
    return (static_cast<std::uint8_t>(set) & static_cast<std::uint8_t>(mode)) != 0;
}

struct SessionSystem
{
    std::string name; // as in the scheduler
    RunsIn runsIn = RunsIn::World;
};

// Registers every gameplay system in its stage, in frame order (ARCHITECTURE
// §5.3). Simulation runs in FixedUpdate with fixedDt; presentation uses the
// frame dt. The table is the only place that says in which order and in which
// modes the systems run. Returns every system with its modes, in the order of the table.
std::vector<SessionSystem> buildSessionSchedule(SessionScheduler &scheduler);

// Logs order(stage) for every stage, then which of `systems` run only in a battle,
// only outside one, and under an overlay, at DEBUG.
void logSessionSchedule(const SessionScheduler &scheduler, const std::vector<SessionSystem> &systems);

} // namespace pokemon_rpg
