#pragma once

#include "engine/input/KeyBindings.h"
#include "pokemon_rpg/state/GameplayIntent.h"

namespace pokemon_rpg
{
namespace GameplayBindings
{
    // The default keymaps. Rebinding = bind() on the result. Exploration and
    // battle share the same keys for: WASD/arrows move, LShift sprints, Space
    // jumps, Escape pauses, I opens the inventory.

    // Outside a battle: the shared keys, and E interacts. No attacks.
    engine::KeyBindings<GameplayIntent> makeExploration();
    // In a battle: the shared keys, 1-4 attack with move slots 0-3 and a right
    // click with the last used move. No interact.
    engine::KeyBindings<GameplayIntent> makeBattle();
    // In Debug builds F5 cycles the debug maps, F7 levels the player up and F8
    // gives it the newer moves (GameplayState.cpp); empty in Release.
    engine::KeyBindings<GameplayIntent> makeDebug();
}

} // namespace pokemon_rpg
