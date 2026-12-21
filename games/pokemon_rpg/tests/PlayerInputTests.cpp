// Tests for PlayerInput (pokemon_rpg/session/PlayerInput.h): what it keeps of the
// frames between two fixed steps (D95, D197). How a session uses it: GameSessionTests.
#include <doctest/doctest.h>

#include "pokemon_rpg/session/PlayerInput.h"

namespace pokemon_rpg
{
using engine::Vec2f;

TEST_SUITE("PlayerInput")
{
    TEST_CASE("what is held is the last frame's")
    {
        PlayerInput input;
        ActorIntentComponent held;
        held.move = Vec2f{-1.f, 0.f};
        held.sprint = true;
        input.steer(held);
        CHECK(input.pending().move == Vec2f{-1.f, 0.f});
        CHECK(input.pending().sprint);

        held.move = Vec2f{0.f, 1.f};
        held.sprint = false;
        input.steer(held);
        CHECK(input.pending().move == Vec2f{0.f, 1.f});
        CHECK_FALSE(input.pending().sprint);
    }

    TEST_CASE("a press is kept until it is cleared, and what is held stays then")
    {
        PlayerInput input;
        ActorIntentComponent pressed;
        pressed.jump = true;
        pressed.interact = true;
        pressed.attack = AttackRequest{2, Vec2f{3.f, 4.f}};
        pressed.throwBall = Vec2f{5.f, 6.f};
        input.steer(pressed);

        ActorIntentComponent walking; // the keys are up again
        walking.move = Vec2f{1.f, 0.f};
        input.steer(walking);
        CHECK(input.pending().jump);
        CHECK(input.pending().interact);
        REQUIRE(input.pending().attack.has_value());
        CHECK(input.pending().attack->slot == 2);
        REQUIRE(input.pending().throwBall.has_value());
        CHECK(*input.pending().throwBall == Vec2f{5.f, 6.f});

        input.pending().clearPresses(); // as ConsumeInputPresses
        CHECK_FALSE(input.pending().jump);
        CHECK_FALSE(input.pending().interact);
        CHECK_FALSE(input.pending().attack.has_value());
        CHECK_FALSE(input.pending().throwBall.has_value());
        CHECK(input.pending().move == Vec2f{1.f, 0.f});
    }

    TEST_CASE("the last attack counts, with its own slot and aim")
    {
        PlayerInput input;
        ActorIntentComponent pressed;
        pressed.attack = AttackRequest{1, Vec2f{10.f, 0.f}};
        input.steer(pressed);
        pressed.attack = AttackRequest{3, Vec2f{0.f, 20.f}};
        input.steer(pressed);
        input.steer(ActorIntentComponent{});

        REQUIRE(input.pending().attack.has_value());
        CHECK(input.pending().attack->slot == 3);
        CHECK(input.pending().attack->aim == Vec2f{0.f, 20.f});
    }
}

} // namespace pokemon_rpg
