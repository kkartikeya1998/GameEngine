#include "pokemon_rpg/ecs/actor/ActorAction.h"

#include <utility>

namespace pokemon_rpg
{
using engine::Vec2f;

namespace ActorAction
{
    namespace
    {
        std::optional<Vec2f> homeOfMotion(const DashState &dash) { return dash.origin; }
        std::optional<Vec2f> homeOfMotion(const WaveState &) { return std::nullopt; }
        std::optional<Vec2f> homeOfMotion(const ProjectileState &) { return std::nullopt; }
        std::optional<Vec2f> homeOfMotion(const BurstState &) { return std::nullopt; }
        std::optional<Vec2f> homeOfMotion(const ConeState &) { return std::nullopt; }

        bool windingUp(const DashState &dash) { return dash.phase == DashPhase::Windup; }
        bool windingUp(const WaveState &) { return true; } // its action ends when the wave goes
        bool windingUp(const ProjectileState &) { return true; } // the same
        bool windingUp(const BurstState &) { return true; }
        bool windingUp(const ConeState &cone) { return !cone.blowing; } // its action goes on while it blows

        // Where an interrupted motion leaves its actor, one overload per motion
        // type (D103). The dash snaps to its origin, whatever the reason: where
        // it stood (its legs aren't all collision-checked) and the camera held.
        std::optional<Vec2f> restOf(const DashState &dash, InterruptReason) { return dash.origin; }
        // A cast that is cut short leaves its user where it walked to.
        std::optional<Vec2f> restOf(const WaveState &, InterruptReason) { return std::nullopt; }
        std::optional<Vec2f> restOf(const ProjectileState &, InterruptReason) { return std::nullopt; }
        std::optional<Vec2f> restOf(const BurstState &, InterruptReason) { return std::nullopt; }
        std::optional<Vec2f> restOf(const ConeState &, InterruptReason) { return std::nullopt; }
    }

    bool start(ActionComponent &action, UsingMove move)
    {
        if (!std::holds_alternative<Ready>(action.state))
            return false;
        action.state = std::move(move);
        return true;
    }

    void finish(ActionComponent &action) { action.state = Ready{}; }

    std::optional<Vec2f> interrupt(ActionComponent &action, InterruptReason reason)
    {
        std::optional<Vec2f> at;
        if (const UsingMove *move = usingMove(&action))
            at = std::visit([reason](const auto &motion) { return restOf(motion, reason); }, move->motion);
        action.state = Ready{}; // a Hurt ends too: nothing runs it down outside a battle
        return at;
    }

    std::optional<Vec2f> hurt(ActionComponent &action, float seconds, Vec2f push)
    {
        const std::optional<Vec2f> at = interrupt(action, InterruptReason::Hit);
        action.state = Hurt{seconds, push};
        return at;
    }

    void recover(ActionComponent &action, float dt)
    {
        auto *hurt = std::get_if<Hurt>(&action.state);
        if (!hurt)
            return;
        hurt->left -= dt;
        if (hurt->left <= 0.f)
            action.state = Ready{};
    }

    bool isHurt(const ActionComponent *action) { return action && std::holds_alternative<Hurt>(action->state); }

    Vec2f pushOf(const ActionComponent *action)
    {
        const Hurt *hurt = action ? std::get_if<Hurt>(&action->state) : nullptr;
        return hurt ? hurt->push : Vec2f{};
    }

    void keep(ActionComponent &action, KeptAttack attack) { action.kept = attack; }

    void runDownKept(ActionComponent &action, float dt)
    {
        if (!action.kept)
            return;
        action.kept->left -= dt;
        if (action.kept->left <= 0.f)
            action.kept.reset();
    }

    void dropKept(ActionComponent &action) { action.kept.reset(); }

    const UsingMove *usingMove(const ActionComponent *action)
    {
        return action ? std::get_if<UsingMove>(&action->state) : nullptr;
    }

    UsingMove *usingMove(ActionComponent *action) { return action ? std::get_if<UsingMove>(&action->state) : nullptr; }

    bool isWindingUp(const ActionComponent *action)
    {
        const UsingMove *move = usingMove(action);
        return move && std::visit([](const auto &motion) { return windingUp(motion); }, move->motion);
    }

    std::optional<Vec2f> homeOf(const ActionComponent *action)
    {
        const UsingMove *move = usingMove(action);
        if (!move)
            return std::nullopt;
        return std::visit([](const auto &motion) { return homeOfMotion(motion); }, move->motion);
    }
}

} // namespace pokemon_rpg
