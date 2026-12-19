#pragma once

#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// GameplayIntent — what the player asked for this frame, as filled by
// the key bindings (D35) of GameplayState, or of BattleState in a battle.
// `control` goes to GameSession::steer; the other fields are presentation
// requests the state acts on itself.
// ---------------------------------------------------------------------------
struct GameplayIntent
{
    ActorIntentComponent control; // the player's input for GameSession::steer

    bool openPause = false;
    bool openInventory = false;
    bool cycleDebugMap = false; // bound only in Debug builds (ENGINE_DEBUG)
    bool debugLevelUp = false;  // F7, bound only in Debug builds: exp to the next level (E05)
    bool debugTeachMoves = false; // F8, bound only in Debug builds: four of the newer moves
};

} // namespace pokemon_rpg
