#pragma once

#include "game/ecs/player/PlayerControlComponent.h"

// ---------------------------------------------------------------------------
// GameplayIntent — what the player asked for this frame, as filled by
// GameplayState's key bindings (D35). `control` goes to the session tick; the
// other fields are presentation requests GameplayState acts on itself.
// ---------------------------------------------------------------------------
struct GameplayIntent
{
    PlayerControlComponent control;

    bool openPause = false;
    bool openInventory = false;
    bool cycleDebugMap = false; // bound only in Debug builds (ENGINE_DEBUG)
    bool debugBattle = false;   // bound only in Debug builds; removed in B12
};
