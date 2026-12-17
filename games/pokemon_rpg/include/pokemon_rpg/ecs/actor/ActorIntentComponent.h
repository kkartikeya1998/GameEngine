#pragma once

#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
// What a mover asks for this step (docs/actor_state, D95): a request, never a
// result. The player's is copied from the session's input by the PlayerIntent
// stage; a brain (CreatureAISystem, BattleAISystem) writes its creature's.
// MovementSystem moves by it. `move` is held until a writer changes it; the
// presses (`jump`) last one step: ConsumeInputPresses clears them on every
// intent, and a refused press lives on only in its acceptor's buffer (the jump
// buffer, ElevationComponent). Added with every mover ("movement", "wander", D94).
struct ActorIntentComponent
{
    engine::Vec2f move{0.f, 0.f}; // a direction; longer than 1 is scaled down to 1
    bool sprint = false;
    bool jump = false; // a press

    void clearPresses() { jump = false; }
};

} // namespace pokemon_rpg
