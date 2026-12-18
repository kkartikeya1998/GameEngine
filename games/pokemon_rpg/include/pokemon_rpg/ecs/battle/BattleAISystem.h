#pragma once

#include <cstddef>

#include "engine/ecs/EntityID.h"

namespace engine { class Random; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
struct BattleConfig;

// ---------------------------------------------------------------------------
// BattleAISystem — the opponents' side of a battle (B11, D54, D61, D129). Each
// step, while `player` is a combatant, it decides whose turn it is, then steers
// every opponent (an entity with BattleAIComponent that is a combatant or in
// reserve).
//
// Turns (D129): while no more opponents fight than may attack
// (Tuning::attackers), all have the turn. Otherwise:
//   - Attacking: has the turn. It ends when its move is over, also if a hit cut
//     it short (a move cut in the very step it began doesn't count), or
//     after TURN_LIMIT s without a move: it can't reach the player;
//   - Lingering: after a move it stands for Tuning::linger s;
//   - Waiting: circles at Tuning::circle. A free turn goes to the one that has
//     waited longest, a tie to the lower BattleAIComponent::order.
// An opponent with no reach takes no turn and doesn't count.
//
// On its turn:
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
//
// Mid-dash (ActorRules: motion-driven) or hurt it is left alone, and in a move's
// windup, when it could walk, it stands. With no reach
// (preferredRange 0) it stands still and never attacks.
//
// A reserve (D137) circles at Tuning::reserveCircle and never attacks. A circle
// is round the player's box centre, from box centre to box centre. One whose way
// round is blocked (MovementSystem zeroed the velocity of the blocked axis, D98)
// turns round, at most every SIDE_REST s; blocked on its way in or out only, it
// slides on round the obstacle.
//
// It writes intents and BattleAIComponent only, never velocity or gait (D95).
// Pure: randomness only from `random`, and only for the jitter.
// ---------------------------------------------------------------------------
namespace BattleAISystem
{
    // Of the move's reach, how far the AI tests: a margin for a player who
    // steps back while the dash is under way.
    constexpr float REACH_FRACTION = 0.9f;
    // The jitter after the cooldown: 0..JITTER_MS ms, in whole ms (D54).
    constexpr int JITTER_MS = 500;
    // A turn without a move is given up after this many seconds.
    constexpr float TURN_LIMIT = 3.f;
    // Seconds between two turns round on the circle.
    constexpr float SIDE_REST = 0.5f;
    // Within this part of the radius of its circle it bends onto it; farther
    // off it heads in or out with MAX_RADIAL of its speed, and round with the rest.
    constexpr float CIRCLE_BAND = 0.25f;
    constexpr float MAX_RADIAL = 0.9f;

    // BattleConfig's part for the AI, in world px and seconds.
    struct Tuning
    {
        std::size_t attackers = 1;
        float circle = 0.f;
        float reserveCircle = 0.f;
        float linger = 0.f;
    };
    Tuning tuningOf(const BattleConfig &config, float tileSize);

    void update(engine::Registry &registry, engine::EntityID player, const Tuning &tuning, engine::Random &random,
                float dt);
}

} // namespace pokemon_rpg
