#pragma once

#include "engine/input/KeyBindings.h"
#include "pokemon_rpg/state/GameplayIntent.h"

namespace pokemon_rpg
{
namespace GameplayBindings
{
    // The default keymaps. Rebinding = bind() on the result. Exploration and
    // battle share the same keys for: WASD/arrows move, LShift sprints, Space
    // jumps, P throws a ball at the mouse, Escape pauses, I opens the inventory.

    // Outside a battle: the shared keys, E or a left click interacts, T opens the team. No attacks.
    engine::KeyBindings<GameplayIntent> makeExploration();
    // In a battle: the shared keys; left click, right click, E and Q attack with move
    // slots 0-3, and 1-6 switch to that one of the team (D233). No interact.
    engine::KeyBindings<GameplayIntent> makeBattle();
    // In Debug builds F5 cycles the scenes, F7 levels the player up, F8 gives it
    // the newer moves, F9 adds a Pokemon to the team and F10 has the next one of
    // it lead (GameplayState.cpp); empty in Release.
    engine::KeyBindings<GameplayIntent> makeDebug();
}

} // namespace pokemon_rpg
