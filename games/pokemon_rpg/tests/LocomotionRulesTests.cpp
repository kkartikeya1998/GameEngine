// Tests for LocomotionRules (pokemon_rpg/ecs/movement/LocomotionRules.h): the
// profile of each locomotion mode (docs/actor_state, M06, D109).
#include <doctest/doctest.h>

#include <string>
#include <variant>

#include "engine/ecs/Registry.h"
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

    TEST_CASE("a kind names a mode and back; a set of kinds")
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
}

} // namespace pokemon_rpg
