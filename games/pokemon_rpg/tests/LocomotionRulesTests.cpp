// Tests for LocomotionRules (pokemon_rpg/ecs/movement/LocomotionRules.h): the
// profile of each locomotion mode (docs/11_actor_state, M06, D109).
#include <doctest/doctest.h>

#include <string>
#include <variant>

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

TEST_SUITE("LocomotionRules")
{
    TEST_CASE("on foot: walking tiles, may jump, ballistic, idle / walk / run")
    {
        const LocomotionProfile profile = LocomotionRules::profileOf(OnFoot{});
        CHECK(profile.passable == Traversal::Walking);
        CHECK(profile.jumpAllowed);
        CHECK(profile.vertical == VerticalModel::Ballistic);
        CHECK(std::string(profile.clips.idle) == "idle");
        CHECK(std::string(profile.clips.walk) == "walk");
        CHECK(std::string(profile.clips.run) == "run");
    }

    TEST_CASE("flying: ground and water, no jump, hover, the hover clip (D112, D113, D115)")
    {
        const LocomotionProfile profile = LocomotionRules::profileOf(LocomotionMode{Flying{}});
        CHECK(profile.passable == (Traversal::Walking | Traversal::Flying));
        CHECK_FALSE(profile.jumpAllowed);
        CHECK(profile.vertical == VerticalModel::Hover);
        CHECK(std::string(profile.clips.idle) == "hover");
        CHECK(std::string(profile.clips.walk) == "hover");
        CHECK(std::string(profile.clips.run) == "hover");
    }

    TEST_CASE("a kind names a mode and back - a set of kinds")
    {
        CHECK(kindOf(OnFoot{}) == LocomotionKind::OnFoot);
        CHECK(kindOf(Flying{}) == LocomotionKind::Flying);
        CHECK(std::holds_alternative<Flying>(modeOf(LocomotionKind::Flying)));
        CHECK(std::holds_alternative<OnFoot>(modeOf(LocomotionKind::OnFoot)));

        LocomotionKinds kinds;
        CHECK_FALSE(kinds.has(LocomotionKind::OnFoot));
        kinds.add(LocomotionKind::Flying);
        CHECK(kinds.has(LocomotionKind::Flying));
        CHECK_FALSE(kinds.has(LocomotionKind::OnFoot));
        CHECK(LocomotionComponent{}.modes == LocomotionKinds{LocomotionKind::OnFoot});
    }

    TEST_CASE("an entity's profile is its mode's, and on foot without a LocomotionComponent")
    {
        Registry registry;
        const EntityID bare = registry.create();
        CHECK(LocomotionRules::profileOf(registry, bare).passable == Traversal::Walking);
        CHECK(LocomotionRules::profileOf(registry, bare).jumpAllowed);

        const EntityID walker = registry.create();
        registry.add<LocomotionComponent>(walker);
        CHECK(LocomotionRules::profileOf(registry, walker).passable == Traversal::Walking);
        CHECK(LocomotionRules::profileOf(registry, walker).vertical == VerticalModel::Ballistic);

        const EntityID flyer = registry.create();
        registry.add<LocomotionComponent>(flyer, Flying{}, LocomotionKinds{LocomotionKind::Flying});
        CHECK(LocomotionRules::profileOf(registry, flyer).vertical == VerticalModel::Hover);
    }

    TEST_CASE("the goal is the mode, and on foot for a landing flyer (D124)")
    {
        CHECK(LocomotionRules::goalOf(LocomotionComponent{}) == LocomotionKind::OnFoot);
        CHECK(LocomotionRules::goalOf(LocomotionComponent{Flying{}, LocomotionKinds{LocomotionKind::Flying}}) ==
              LocomotionKind::Flying);
        CHECK(LocomotionRules::goalOf(LocomotionComponent{Flying{.landing = true},
                                                          LocomotionKinds{LocomotionKind::Flying}}) ==
              LocomotionKind::OnFoot);
    }

    TEST_CASE("request: a kind outside modes is refused - a take-off only from the ground (D110)")
    {
        LocomotionComponent walker; // on foot, may only walk
        CHECK_FALSE(LocomotionRules::request(walker, LocomotionKind::Flying, true));
        CHECK(std::holds_alternative<OnFoot>(walker.mode));
        CHECK(LocomotionRules::request(walker, LocomotionKind::OnFoot, true)); // already: nothing changes

        LocomotionComponent bird{OnFoot{}, LocomotionKinds{LocomotionKind::OnFoot}};
        bird.modes.add(LocomotionKind::Flying);
        CHECK_FALSE(LocomotionRules::request(bird, LocomotionKind::Flying, false)); // mid-jump
        CHECK(std::holds_alternative<OnFoot>(bird.mode));
        CHECK(LocomotionRules::request(bird, LocomotionKind::Flying, true));
        REQUIRE(std::holds_alternative<Flying>(bird.mode));
        CHECK_FALSE(LocomotionRules::isLanding(&bird));
        CHECK(LocomotionRules::isFlying(&bird));
    }

    TEST_CASE("request on foot lands a flyer, which is on foot only at touchDown - flying again calls it off")
    {
        LocomotionComponent bird{Flying{}, LocomotionKinds{LocomotionKind::Flying}};
        bird.modes.add(LocomotionKind::OnFoot);
        LocomotionRules::touchDown(bird); // not landing: nothing
        CHECK(std::holds_alternative<Flying>(bird.mode));

        CHECK(LocomotionRules::request(bird, LocomotionKind::OnFoot, false));
        CHECK(LocomotionRules::isLanding(&bird));
        CHECK(LocomotionRules::isFlying(&bird)); // until it touches down (D193)
        CHECK(LocomotionRules::profileOf(bird.mode).vertical == VerticalModel::Hover); // still flying down
        CHECK(LocomotionRules::request(bird, LocomotionKind::Flying, false));
        CHECK_FALSE(LocomotionRules::isLanding(&bird));

        CHECK(LocomotionRules::request(bird, LocomotionKind::OnFoot, false));
        LocomotionRules::touchDown(bird);
        CHECK(std::holds_alternative<OnFoot>(bird.mode));
        CHECK_FALSE(LocomotionRules::isFlying(&bird));
        CHECK(LocomotionRules::isLanding(nullptr) == false);
        CHECK_FALSE(LocomotionRules::isFlying(nullptr));

        LocomotionComponent always{Flying{}, LocomotionKinds{LocomotionKind::Flying}};
        CHECK_FALSE(LocomotionRules::request(always, LocomotionKind::OnFoot, false)); // never lands
        CHECK_FALSE(LocomotionRules::isLanding(&always));
    }

    TEST_CASE("hoverHeightOf: the height, the battle's in a battle, 0 while landing (D114)")
    {
        const VerticalMotion::Hover hover{96.f, 12.f, 6.f, 5.f, 1.2f};
        Registry registry;
        const EntityID bird = registry.create();
        CHECK(LocomotionRules::hoverHeightOf(registry, bird, hover) == 96.f); // no component
        registry.add<LocomotionComponent>(bird, Flying{}, LocomotionKinds{LocomotionKind::Flying});
        CHECK(LocomotionRules::hoverHeightOf(registry, bird, hover) == 96.f);
        registry.add<CombatantComponent>(bird);
        CHECK(LocomotionRules::hoverHeightOf(registry, bird, hover) == 12.f);
        registry.get<LocomotionComponent>(bird)->mode = Flying{true};
        CHECK(LocomotionRules::hoverHeightOf(registry, bird, hover) == 0.f); // landing, even in a battle
    }
}

} // namespace pokemon_rpg
