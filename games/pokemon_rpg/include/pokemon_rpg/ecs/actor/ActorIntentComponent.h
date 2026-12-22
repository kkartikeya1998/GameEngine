#pragma once

#include <cstddef>
#include <optional>

#include "engine/math/Vec2.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"

namespace pokemon_rpg
{
// Use the move in `slot` (0–3) of the actor's moveset, aimed at `aim` (world px).
// No slot: the one it used last (MovesetComponent::lastUsed).
struct AttackRequest
{
    std::optional<std::size_t> slot = 0;
    engine::Vec2f aim{0.f, 0.f};
};

// What an actor asks for this step (docs/11_actor_state, D95): a request, never a
// result. The player's is copied from the session's input by the PlayerIntent
// stage; a brain (CreatureAISystem, BattleAISystem) writes its creature's.
// MovementSystem moves by it, BattleDirector uses its attack, InteractionSystem
// its interact. `move` is held until a writer changes it; the presses (`jump`,
// `attack`, `throwBall`, `switchTo`, `interact`, `locomotion`) last one step: ConsumeInputPresses clears them on every
// intent, and a refused press lives on only in its acceptor's buffer (the jump
// buffer, ElevationComponent). Added with every mover ("movement", "wander", D94).
// The session also keeps one as its frame bridge (in its PlayerInput).
struct ActorIntentComponent
{
    engine::Vec2f move{0.f, 0.f}; // a direction; longer than 1 is scaled down to 1
    bool sprint = false;
    bool jump = false;                   // a press
    std::optional<AttackRequest> attack; // a press
    std::optional<engine::Vec2f> throwBall; // a press: throw a ball at this point (world px; CaptureService)
    // A press: the one at this place of the player's team fights on (0-5, in the order
    // before the battle, 0 being who led; BattleDirector, D233). Only the player's.
    std::optional<std::size_t> switchTo;
    bool interact = false;               // a press
    // A press: become this kind (take off, land; D110), taken by
    // MovementSystem through LocomotionRules::request.
    std::optional<LocomotionKind> locomotion;

    void clearPresses()
    {
        jump = false;
        attack.reset();
        throwBall.reset();
        switchTo.reset();
        interact = false;
        locomotion.reset();
    }
};

} // namespace pokemon_rpg
