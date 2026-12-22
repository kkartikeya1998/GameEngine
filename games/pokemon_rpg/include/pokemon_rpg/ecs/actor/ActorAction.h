#pragma once

#include <optional>
#include <variant>

#include "engine/math/Vec2.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// ActorAction — the only code that changes an actor's action (D92): start,
// finish, interrupt, hurt and recover, and the kept attack press (D99), which
// none of them touches. The queries take a
// pointer, so a caller passes registry.get<ActionComponent>(id) as it is: an
// entity without one is doing nothing.
// ---------------------------------------------------------------------------
namespace ActorAction
{
    // Starts `move` if the actor is Ready. False, and nothing changes, otherwise.
    [[nodiscard]] bool start(ActionComponent &action, UsingMove move);

    // Back to Ready, whatever it was doing.
    void finish(ActionComponent &action);

    // Ends a move before its motion does, for `reason`, or a Hurt: back to
    // Ready. Returns where the motion leaves the actor (each motion type says,
    // D103: a dash at its origin), for the caller to put it there; none if it
    // stays where it is (it used no move, or cast a wave).
    [[nodiscard]] std::optional<engine::Vec2f> interrupt(ActionComponent &action, InterruptReason reason);

    // A hit: interrupts the move it uses, if any (InterruptReason::Hit), then
    // Hurt for `seconds`, from the start again if it was hurt already (D106), and
    // pushed by `push` world px/s meanwhile, in place of an earlier push (D240).
    // Returns what interrupt returned.
    [[nodiscard]] std::optional<engine::Vec2f> hurt(ActionComponent &action, float seconds, engine::Vec2f push = {});

    // A step of a Hurt: `dt` less left; Ready when none is. Nothing otherwise.
    void recover(ActionComponent &action, float dt);

    // Keeps `attack`, replacing any kept one.
    void keep(ActionComponent &action, KeptAttack attack);

    // After a refused try: `dt` less left; dropped when none is left.
    void runDownKept(ActionComponent &action, float dt);

    // Forgets the kept press, if any.
    void dropKept(ActionComponent &action);

    // Whether it is hurt (false without a component).
    bool isHurt(const ActionComponent *action);

    // What a hit pushes it by (world px/s); 0 for anybody who isn't hurt.
    engine::Vec2f pushOf(const ActionComponent *action);

    // The move it is using, or nullptr (Ready, Hurt, or no component).
    const UsingMove *usingMove(const ActionComponent *action);
    UsingMove *usingMove(ActionComponent *action);

    // Whether it is in the windup of its move: the tell, before the dash or the wave.
    bool isWindingUp(const ActionComponent *action);

    // The state of its move's motion if that motion is a T, or nullptr.
    template <class T>
    const T *motion(const ActionComponent *action)
    {
        const UsingMove *move = usingMove(action);
        return move ? std::get_if<T>(&move->motion) : nullptr;
    }
    template <class T>
    T *motion(ActionComponent *action)
    {
        UsingMove *move = usingMove(action);
        return move ? std::get_if<T>(&move->motion) : nullptr;
    }

    // The position its motion brings it back to (a dash's origin), where the
    // camera stays meanwhile (D60); none when it uses no move
    // or one that doesn't bring it anywhere.
    std::optional<engine::Vec2f> homeOf(const ActionComponent *action);
}

} // namespace pokemon_rpg
