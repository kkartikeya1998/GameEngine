#pragma once

#include "engine/ecs/EntityID.h"

namespace engine { class Random; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// BattleAISystem — the opponent's side of a battle (B11, D54, D61). For each
// entity with BattleAIComponent + CombatantComponent, while `player` is a
// combatant too:
//   - mid-dash (ActorRules: motion-driven): left alone; MoveMotionSystem moves it;
//   - no reach (preferredRange 0): stands still, never attacks;
//   - out of reach: walks towards the player's box centre (its intent's
//     `move`: AIMovement moves it at its FreeMovementComponent's speed, D97);
//   - in reach: stops (a zero `move`) and, once its cooldown is over and its
//     thinkTimer has run out, sets intent {attack, slot 0, aim = the
//     player's box centre} and draws a new thinkTimer of 0–0.5 s from
//     `random`. BattleDirector uses the intent in the same step; one it
//     refuses is dropped, and the AI sets it again after the next jitter.
// "In reach": the AI's box, swept from its box centre towards the aim by
// REACH_FRACTION of preferredRange, touches the player's box
// (MoveMotionSystem::sweepEntry), so a dash started there reaches it.
// It writes intents only, never velocity or gait (D95). Pure: reads and
// writes components only, randomness only from `random`.
// ---------------------------------------------------------------------------
namespace BattleAISystem
{
    // Of the move's reach, how far the AI tests: a margin for a player who
    // steps back while the dash is under way.
    constexpr float REACH_FRACTION = 0.9f;
    // The jitter after the cooldown: 0..JITTER_MS ms, in whole ms (D54).
    constexpr int JITTER_MS = 500;

    void update(engine::Registry &registry, engine::EntityID player, engine::Random &random, float dt);
}

} // namespace pokemon_rpg
