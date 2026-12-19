#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
// An opponent's part in the turns (D129).
enum class BattleTurn : std::uint8_t
{
    Waiting,   // circles the player until its turn comes
    Attacking, // has the turn: flies in and attacks, as a single opponent does
    Lingering, // stands where its attack ended, so it can be answered
};

// How one of an opponent's moves reaches the player, in world px and seconds: all that
// BattleAISystem knows about a move (D168). Made from the move's motion by AIMoves
// (domain).
struct AIMove
{
    enum class Kind : std::uint8_t
    {
        Dash,        // the user's box goes `range` far
        Wave,        // a square of `size` goes `range` far, from in front of the user
        Projectile,  // a square of `size` goes `range` far, until something stops it
        Cone,        // a jet `range` long, from the edge of the user's box, `size` wide at its end
        BurstAt,     // goes off at the aim, at most `range` away
        BurstAround, // an ellipse of `radii` around the user
    };
    Kind kind = Kind::Dash;
    std::size_t slot = 0; // of the moveset
    float range = 0.f;
    float size = 0.f;
    engine::Vec2f radii{0.f, 0.f};
    // The heights above its user's feet at which a wall or a prop is in its way (not for
    // a Dash and a Wave).
    float bottom = 0.f;
    float top = 0.f;
    // From the press until it is under way (a burst: until it hits), and then its speed
    // (px/s; 0: it is there at once). For an aim ahead of the player.
    float delay = 0.f;
    float speed = 0.f;
};

// The battle AI of an opponent (BattleAISystem, B11). Runtime only: added to
// every opponent by BattleDirector at the battle's start, a reserve too (it
// circles), and removed when the opponent leaves. The director fills `order`,
// `moves` and `aimsAhead` and starts the rest afresh when a reserve joins; from then on
// only BattleAISystem writes it. It walks at its FreeMovementComponent's speed (D97).
struct BattleAIComponent
{
    // Its place in the roster: of two that waited equally long the lower goes first.
    int order = 0;
    // Seconds of jitter (0–0.5 s, D54) still to wait before the next attack.
    // Drawn when the AI attacks; counts down only once the combatant's
    // cooldown is over, so the wait between attacks is cooldown + jitter.
    float thinkTimer = 0.f;
    // The moves it knows, in slot order. Without one it neither approaches nor attacks,
    // nor takes a turn.
    std::vector<AIMove> moves;
    // Whether it aims where a walking player will be, not where they are (D170).
    bool aimsAhead = false;

    // The move it goes for, an index into `moves`; none until it draws the next one.
    std::optional<std::size_t> chosen;
    float outOfReach = 0.f; // seconds it has gone for that move without getting into its reach

    BattleTurn turn = BattleTurn::Waiting;
    float turnTime = 0.f; // seconds in `turn` so far
    bool struck = false;  // Attacking: its move has begun

    float side = 1.f;        // which way round it circles: 1 clockwise on the screen, -1 the other way
    float sideRest = 0.f;    // seconds before it may turn round again
    bool circling = false;   // whether it circled in the last step, so a standstill means something is in its way
};

} // namespace pokemon_rpg
