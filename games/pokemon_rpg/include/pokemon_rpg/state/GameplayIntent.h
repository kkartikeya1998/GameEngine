#pragma once

#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// GameplayIntent — what the player asked for this frame, as filled by
// GameplayState's key bindings (D35). `control` goes to the session tick; the
// other fields are presentation requests GameplayState acts on itself.
// ---------------------------------------------------------------------------
struct GameplayIntent
{
    ActorIntentComponent control; // the player's input for GameSession::tick

    bool openPause = false;
    bool openInventory = false;
    bool cycleDebugMap = false; // bound only in Debug builds (ENGINE_DEBUG)
    bool debugLevelUp = false;  // F7, bound only in Debug builds: exp to the next level (E05)
    bool debugTeachMoves = false; // F8, bound only in Debug builds: four of the newer moves
};

} // namespace pokemon_rpg
