#include "pokemon_rpg/ecs/actor/ActorAction.h"

#include <utility>

namespace pokemon_rpg
{
using engine::Vec2f;

namespace ActorAction
{
    namespace
    {
        Vec2f homeOfMotion(const DashState &dash) { return dash.origin; }
    }

    bool start(ActionComponent &action, UsingMove move)
    {
        if (!std::holds_alternative<Ready>(action.state))
            return false;
        action.state = std::move(move);
        return true;
    }

    void finish(ActionComponent &action) { action.state = Ready{}; }

    const UsingMove *usingMove(const ActionComponent *action)
    {
        return action ? std::get_if<UsingMove>(&action->state) : nullptr;
    }

    UsingMove *usingMove(ActionComponent *action) { return action ? std::get_if<UsingMove>(&action->state) : nullptr; }

    std::optional<Vec2f> homeOf(const ActionComponent *action)
    {
        const UsingMove *move = usingMove(action);
        if (!move)
            return std::nullopt;
        return std::visit([](const auto &motion) { return homeOfMotion(motion); }, move->motion);
    }
}

} // namespace pokemon_rpg
