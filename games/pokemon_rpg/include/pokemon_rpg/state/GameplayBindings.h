#pragma once

#include "engine/input/KeyBindings.h"
#include "pokemon_rpg/state/GameplayIntent.h"

namespace pokemon_rpg
{
namespace GameplayBindings
{
    // The default gameplay keymap: WASD/arrows move, LShift sprints, Space
    // jumps, E interacts, Escape pauses, I opens the inventory, and in Debug
    // builds F5 cycles the debug maps, F7 levels the player up and F8 gives it the newer moves (GameplayState.cpp). Rebinding = bind() on the result.
    engine::KeyBindings<GameplayIntent> makeDefault();
}

} // namespace pokemon_rpg
