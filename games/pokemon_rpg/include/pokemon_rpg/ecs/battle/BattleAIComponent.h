#pragma once

#include <cstddef>
#include <cstdint>
#include <variant>
#include <vector>

#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
// What an opponent is doing in a battle (D172): one alternative per state, each with the
// data that lasts as long as it does. BattleAISystem changes it.
//
//   AIWaiting -> AIApproaching -> AIAttacking -> AIResting -> AIWaiting
//
// It has the turn (D129) while it approaches or attacks.

// Waits for a free turn: circles the player. A single opponent gets one in the same step.
struct AIWaiting
{
    float time = 0.f; // seconds so far: the longest waiting one goes next
};

// Has drawn a move and walks to where that one reaches.
struct AIApproaching
{
    std::size_t move = 0;   // an index into BattleAIComponent::moves
    float time = 0.f;       // seconds so far
    float outOfReach = 0.f; // seconds since the move last reached the player
};

// Uses its move.
struct AIAttacking
{
};

// After its move, also one cut short by a hit: the player's chance to answer.
struct AIResting
{
    float left = 0.f; // seconds
    float way = 0.f;  // 0: stands; 1 or -1: walks round the player, as BattleAIComponent::side
};

using AIState = std::variant<AIWaiting, AIApproaching, AIAttacking, AIResting>;

// How one of an opponent's moves reaches the player, in world px and seconds: all that
// BattleAISystem knows about a move (D168). Made from the move's motion by AIMoves
// (domain).
struct AIMove
{
    enum class Kind : std::uint8_t
    {
        Dash,        // the user's box goes `range` far
        Wave,        // a front `size` wide and `depth` deep goes `range` far, from the middle of the user
        Projectile,  // a square of `size` goes `range` far, until something stops it
        Cone,        // a jet `range` long, from the edge of the user's box, `size` wide at its end
        BurstAt,     // goes off at the aim, at most `range` away
        BurstAround, // an ellipse of `radii` around the user
    };
    Kind kind = Kind::Dash;
    std::size_t slot = 0; // of the moveset
    int weight = 1;       // how often it is drawn, against the others' (D175)
    float range = 0.f;
    float size = 0.f;
    float depth = 0.f; // a Wave's only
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
    // The moves it knows, in slot order. Without one it neither approaches nor attacks,
    // nor takes a turn.
    std::vector<AIMove> moves;
    // Whether it aims where a walking player will be, not where they are (D170).
    bool aimsAhead = false;

    AIState state = AIWaiting{};

    float side = 1.f;        // which way round it circles while it waits: 1 clockwise on the screen, -1 the other way
    float sideRest = 0.f;    // seconds before it may turn round again
    bool circling = false;   // whether it circled in the last step, so a standstill means something is in its way
};

} // namespace pokemon_rpg
