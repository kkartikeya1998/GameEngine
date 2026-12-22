#pragma once

#include <cstddef>

#include "engine/ecs/EntityID.h"
#include "engine/math/Range.h"

namespace engine { class Random; }
namespace engine { class Registry; }
namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{
struct BattleConfig;
class INavigationQuery;

// ---------------------------------------------------------------------------
// BattleAISystem — the opponents' side of a battle (B11, D54, D61, D129, D168, D172, D209). Each
// step, while `player` is a combatant, it moves every opponent's AIState on, then steers
// them (an entity with BattleAIComponent that is a combatant or in reserve).
//
// The states:
//   - AIWaiting: circles, with Tuning::circle between its body and the player's (each half
//     the diagonal of its box, D209), but no farther out than the reserves, until a turn is
//     free: so a large one is out of a dash's reach too. At most
//     Tuning::attackers have one at a time (D129), so against a single opponent it always
//     is, and it goes on in the same step. The turn goes to the one that has waited
//     longest, a tie to the lower BattleAIComponent::order. It then draws its move, one of
//     those that aren't on cooldown (D174), by their weights (D175); a single one isn't drawn;
//   - AIApproaching: has the turn and goes for that move:
//       - out of its reach, or with something in its way, it walks towards the player's box
//         centre (its intent's `move`: AIMovement moves it at its FreeMovementComponent's
//         speed, D97). After CHOICE_LIMIT s out of reach it draws another one;
//       - in reach it stops (a zero `move`; it never backs off) and sets intent {attack, the
//         move's slot, the aim}, in every step until the move has begun. BattleDirector uses
//         the intent in the same step, or refuses it.
//     While others wait, it loses the turn after TURN_LIMIT s: it can't reach the player;
//   - AIAttacking: uses the move, standing. It is over when the move is, also if a hit cut it
//     short (one cut in the very step it began doesn't count: it tries again);
//   - AIResting: no longer has the turn. For a random time (Tuning::rest, D173) it
//     stands or walks round the player at the distance it is at, so it can be answered. A hit
//     doesn't make it rest longer. It rests on until a move is available.
// An opponent without moves takes no turn, doesn't count, and stands still.
//
// "In reach": the move, started now and going REACH_FRACTION of its way towards the aim,
// touches the player's box there (a dash: the AI's own box does).
// "In its way" (D169): for a projectile, a burst and a cone, a wall or a prop at the move's
// height between the AI's box centre and the aim (MovePath::isClear). A wave goes through
// walls, and a dash just tries.
//
// The aim is the player's box centre. With BattleAIComponent::aimsAhead, a projectile and
// a burst with a range are aimed where a walking player will be when they get there
// (D170), unless that is behind a wall or past the AI itself.
//
// Mid-dash (ActorRules: motion-driven) or hurt it is left alone, and while it uses any
// other move, when it could walk, it stands. Its state goes on meanwhile.
//
// A reserve (D137) circles at Tuning::reserveCircle, from box centre to box centre, and
// never attacks. Every circle is round the player's box centre. One whose way
// round is blocked (MovementSystem zeroed the velocity of the blocked axis, D98)
// turns round, at most every SIDE_REST s; blocked on its way in or out only, it
// slides on round the obstacle.
//
// It writes intents and BattleAIComponent only, never velocity or gait (D95).
// Pure: randomness only from `random`, and only for the move and the rest.
// ---------------------------------------------------------------------------
namespace BattleAISystem
{
    // Of the move's reach, how far the AI tests: a margin for a player who
    // steps back while the dash is under way.
    constexpr float REACH_FRACTION = 0.9f;
    // A chosen move is given up after this many seconds out of its reach, as the player
    // keeps away. At 0.5 tiles/s enough to walk from a projectile's reach up to a dash's.
    constexpr float CHOICE_LIMIT = 6.f;
    // A turn without a move is given up after this many seconds, if others wait.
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
        float circle = 0.f;        // between the two bodies
        float reserveCircle = 0.f; // between the two middles; more than `circle`
        engine::Range<float> rest; // seconds
    };
    Tuning tuningOf(const BattleConfig &config, float tileSize);

    // `navigation` and `spatial` tell what is in a move's way.
    void update(engine::Registry &registry, const INavigationQuery &navigation, const engine::SpatialIndex &spatial,
                engine::EntityID player, const Tuning &tuning, engine::Random &random, float dt);
}

} // namespace pokemon_rpg
