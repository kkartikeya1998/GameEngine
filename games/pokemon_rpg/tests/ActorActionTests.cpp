// Tests for ActorAction (pokemon_rpg/ecs/actor/ActorAction.h): the only writer
// of an actor's action, and its queries (docs/11_actor_state, M02, D91, D92).
#include <doctest/doctest.h>

#include <optional>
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

    // --- the kept attack press (M04, D99) ---

    TEST_CASE("nothing is kept at first - keep holds one press and a newer one replaces it")
    {
        ActionComponent action;
        CHECK_FALSE(action.kept.has_value());
        ActorAction::keep(action, KeptAttack{0, {1.f, 2.f}, 0.25f});
        REQUIRE(action.kept.has_value());
        CHECK(action.kept->slot == 0);
        ActorAction::keep(action, KeptAttack{2, {3.f, 4.f}, 0.25f});
        REQUIRE(action.kept.has_value());
        CHECK(action.kept->slot == 2);
        CHECK(action.kept->aim == Vec2f{3.f, 4.f});
    }

    TEST_CASE("runDownKept takes dt off and drops the press when no time is left - dropKept forgets it")
    {
        ActionComponent action;
        ActorAction::keep(action, KeptAttack{1, {}, 0.25f});
        ActorAction::runDownKept(action, 0.1f);
        REQUIRE(action.kept.has_value());
        CHECK(action.kept->left == doctest::Approx(0.15f));
        ActorAction::runDownKept(action, 0.15f);
        CHECK_FALSE(action.kept.has_value());
        ActorAction::runDownKept(action, 0.1f); // nothing kept: nothing happens
        CHECK_FALSE(action.kept.has_value());

        ActorAction::keep(action, KeptAttack{1, {}, 0.25f});
        ActorAction::dropKept(action);
        CHECK_FALSE(action.kept.has_value());
    }

    TEST_CASE("interrupt ends a dash: Ready, and it is left at its origin whatever the reason (D103)")
    {
        for (const InterruptReason reason : {InterruptReason::BattleEnded, InterruptReason::Hit})
        {
            ActionComponent action;
            REQUIRE(ActorAction::start(action, dashFrom({32.f, 48.f})));
            ActorAction::motion<DashState>(&action)->phase = DashPhase::Out; // part way out
            const std::optional<Vec2f> at = ActorAction::interrupt(action, reason);
            REQUIRE(at.has_value());
            CHECK(*at == Vec2f{32.f, 48.f});
            CHECK(std::holds_alternative<Ready>(action.state));
            CHECK(ActorAction::start(action, dashFrom({0.f, 0.f}))); // free again
        }
    }

    TEST_CASE("interrupt when Ready changes nothing and leaves it where it is")
    {
        ActionComponent action;
        CHECK_FALSE(ActorAction::interrupt(action, InterruptReason::BattleEnded).has_value());
        CHECK(std::holds_alternative<Ready>(action.state));
    }

    TEST_CASE("interrupt ends a Hurt too: Ready, and nowhere to be put")
    {
        ActionComponent action;
        (void)ActorAction::hurt(action, 0.2f); // from Ready: nowhere to be put
        CHECK_FALSE(ActorAction::interrupt(action, InterruptReason::BattleEnded).has_value());
        CHECK(std::holds_alternative<Ready>(action.state));
    }

    TEST_CASE("interrupt leaves the kept press alone")
    {
        ActionComponent action;
        ActorAction::keep(action, KeptAttack{1, {}, 0.25f});
        REQUIRE(ActorAction::start(action, dashFrom({0.f, 0.f})));
        (void)ActorAction::interrupt(action, InterruptReason::Hit); // where it is left doesn't matter here
        CHECK(action.kept.has_value());
    }

    TEST_CASE("hurt from Ready: Hurt for its time, using nothing, with no home, and nowhere to be put")
    {
        ActionComponent action;
        CHECK_FALSE(ActorAction::hurt(action, 0.2f).has_value());
        REQUIRE(ActorAction::isHurt(&action));
        CHECK(std::get<Hurt>(action.state).left == doctest::Approx(0.2f));
        CHECK(ActorAction::usingMove(&action) == nullptr);
        CHECK_FALSE(ActorAction::homeOf(&action).has_value());
        CHECK_FALSE(ActorAction::start(action, dashFrom({0.f, 0.f}))); // no move while hurt
        CHECK(ActorAction::isHurt(&action));
    }

    TEST_CASE("hurt while using a move interrupts it: it is left at the dash's origin (D103)")
    {
        ActionComponent action;
        REQUIRE(ActorAction::start(action, dashFrom({16.f, 24.f})));
        const std::optional<Vec2f> at = ActorAction::hurt(action, 0.2f);
        REQUIRE(at.has_value());
        CHECK(*at == Vec2f{16.f, 24.f});
        CHECK(ActorAction::isHurt(&action));
    }

    TEST_CASE("a hit while hurt starts the time again (D106)")
    {
        ActionComponent action;
        (void)ActorAction::hurt(action, 0.2f); // from Ready: nowhere to be put
        ActorAction::recover(action, 0.15f);
        REQUIRE(std::get<Hurt>(action.state).left == doctest::Approx(0.05f));
        (void)ActorAction::hurt(action, 0.2f);
        CHECK(std::get<Hurt>(action.state).left == doctest::Approx(0.2f));
    }

    TEST_CASE("a hurt one is pushed until its Hurt is over, and a new hit's push replaces it (D240)")
    {
        ActionComponent action;
        CHECK(ActorAction::pushOf(nullptr) == Vec2f{0.f, 0.f});
        CHECK(ActorAction::pushOf(&action) == Vec2f{0.f, 0.f}); // Ready
        (void)ActorAction::hurt(action, 0.2f, {30.f, -40.f});
        ActorAction::recover(action, 0.1f);
        CHECK(ActorAction::pushOf(&action) == Vec2f{30.f, -40.f}); // evenly
        (void)ActorAction::hurt(action, 0.2f, {50.f, 0.f});
        CHECK(ActorAction::pushOf(&action) == Vec2f{50.f, 0.f});
        (void)ActorAction::hurt(action, 0.2f); // by a move without a knockback
        CHECK(ActorAction::pushOf(&action) == Vec2f{0.f, 0.f});

        (void)ActorAction::hurt(action, 0.2f, {50.f, 0.f});
        SUBCASE("it runs down") { ActorAction::recover(action, 0.2f); }
        SUBCASE("the battle ends") { (void)ActorAction::interrupt(action, InterruptReason::BattleEnded); }
        CHECK(ActorAction::pushOf(&action) == Vec2f{0.f, 0.f});
        REQUIRE(ActorAction::start(action, dashFrom({0.f, 0.f})));
        CHECK(ActorAction::pushOf(&action) == Vec2f{0.f, 0.f}); // a dash is no push
    }

    TEST_CASE("recover runs Hurt down and ends it Ready - it does nothing to Ready or a move")
    {
        ActionComponent action;
        (void)ActorAction::hurt(action, 0.2f);
        ActorAction::recover(action, 0.1f);
        CHECK(ActorAction::isHurt(&action));
        ActorAction::recover(action, 0.1f);
        CHECK(std::holds_alternative<Ready>(action.state));
        ActorAction::recover(action, 1.f);
        CHECK(std::holds_alternative<Ready>(action.state));

        REQUIRE(ActorAction::start(action, dashFrom({0.f, 0.f})));
        ActorAction::recover(action, 1.f);
        CHECK(ActorAction::usingMove(&action) != nullptr);
        CHECK_FALSE(ActorAction::isHurt(nullptr));
    }

    TEST_CASE("hurt and recover leave the kept press alone")
    {
        ActionComponent action;
        ActorAction::keep(action, KeptAttack{1, {}, 0.25f});
        (void)ActorAction::hurt(action, 0.2f);
        ActorAction::recover(action, 0.2f);
        CHECK(action.kept.has_value());
    }

    TEST_CASE("start and finish leave the kept press alone")
    {
        ActionComponent action;
        ActorAction::keep(action, KeptAttack{1, {}, 0.25f});
        REQUIRE(ActorAction::start(action, dashFrom({0.f, 0.f})));
        CHECK(action.kept.has_value());
        ActorAction::finish(action);
        CHECK(action.kept.has_value());
    }
}

} // namespace pokemon_rpg
