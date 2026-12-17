// Tests for ActorAction (pokemon_rpg/ecs/actor/ActorAction.h): the only writer
// of an actor's action, and its queries (docs/actor_state, M02, D91, D92).
#include <doctest/doctest.h>

#include <utility>
#include <variant>

#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"

namespace pokemon_rpg
{
using engine::Vec2f;

namespace
{
    UsingMove dashFrom(Vec2f origin, const char *clip = "attack")
    {
        DashState dash;
        dash.origin = origin;
        dash.dir = {1.f, 0.f};
        return UsingMove{{}, clip, dash};
    }
}

TEST_SUITE("ActorAction")
{
    TEST_CASE("a new action is Ready, using nothing, with no home")
    {
        const ActionComponent action;
        CHECK(std::holds_alternative<Ready>(action.state));
        CHECK(ActorAction::usingMove(&action) == nullptr);
        CHECK(ActorAction::motion<DashState>(&action) == nullptr);
        CHECK_FALSE(ActorAction::homeOf(&action).has_value());
    }

    TEST_CASE("no component is doing nothing")
    {
        const ActionComponent *none = nullptr;
        CHECK(ActorAction::usingMove(none) == nullptr);
        CHECK(ActorAction::motion<DashState>(none) == nullptr);
        CHECK_FALSE(ActorAction::homeOf(none).has_value());
    }

    TEST_CASE("start from Ready uses the move: its clip, its motion and the motion's home")
    {
        ActionComponent action;
        REQUIRE(ActorAction::start(action, dashFrom({10.f, 20.f})));
        const UsingMove *move = ActorAction::usingMove(&action);
        REQUIRE(move != nullptr);
        CHECK(move->clip == "attack");
        const DashState *dash = ActorAction::motion<DashState>(&action);
        REQUIRE(dash != nullptr);
        CHECK(dash->dir == Vec2f{1.f, 0.f});
        const auto home = ActorAction::homeOf(&action);
        REQUIRE(home.has_value());
        CHECK(*home == Vec2f{10.f, 20.f});
    }

    TEST_CASE("start while using a move is refused and changes nothing")
    {
        ActionComponent action;
        REQUIRE(ActorAction::start(action, dashFrom({10.f, 20.f})));
        CHECK_FALSE(ActorAction::start(action, dashFrom({99.f, 99.f}, "walk")));
        CHECK(ActorAction::usingMove(&action)->clip == "attack");
        CHECK(*ActorAction::homeOf(&action) == Vec2f{10.f, 20.f});
    }

    TEST_CASE("the motion can be advanced in place through the non-const query")
    {
        ActionComponent action;
        REQUIRE(ActorAction::start(action, dashFrom({0.f, 0.f})));
        ActorAction::motion<DashState>(&action)->phase = DashPhase::Back;
        CHECK(ActorAction::motion<DashState>(&std::as_const(action))->phase == DashPhase::Back);
    }

    TEST_CASE("finish goes back to Ready, and a move can start again")
    {
        ActionComponent action;
        REQUIRE(ActorAction::start(action, dashFrom({0.f, 0.f})));
        ActorAction::finish(action);
        CHECK(std::holds_alternative<Ready>(action.state));
        CHECK_FALSE(ActorAction::homeOf(&action).has_value());
        CHECK(ActorAction::start(action, dashFrom({5.f, 5.f})));
        CHECK(*ActorAction::homeOf(&action) == Vec2f{5.f, 5.f});
    }

    TEST_CASE("finish when Ready stays Ready")
    {
        ActionComponent action;
        ActorAction::finish(action);
        CHECK(std::holds_alternative<Ready>(action.state));
    }
}

} // namespace pokemon_rpg
