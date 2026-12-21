#pragma once

#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// GameplayIntent — what the player asked for this frame, as filled by
// the key bindings (D35) of ExplorationState, or of BattleState in a battle; the
// debug ones by GameplayState's.
// `control` goes to PlayerInput::steer; the other fields are presentation
// requests the state acts on itself.
// ---------------------------------------------------------------------------
struct GameplayIntent
{
    ActorIntentComponent control; // the player's input for PlayerInput::steer

    bool openPause = false;
    bool openInventory = false;
    bool openTeam = false; // T, only outside a battle
    bool cycleDebugMap = false; // bound only in Debug builds (ENGINE_DEBUG)
    bool debugLevelUp = false;  // F7, bound only in Debug builds: exp to the next level (E05)
    bool debugTeachMoves = false; // F8, bound only in Debug builds: four of the newer moves
    bool debugAddPokemon = false; // F9, bound only in Debug builds: one more in the team
    bool debugNextLeader = false; // F10, bound only in Debug builds: the next of the team leads
};

} // namespace pokemon_rpg
