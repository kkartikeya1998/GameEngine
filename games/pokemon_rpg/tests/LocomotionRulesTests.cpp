// Tests for LocomotionRules (pokemon_rpg/ecs/movement/LocomotionRules.h): the
// profile of each locomotion mode (docs/actor_state, M06, D109).
#include <doctest/doctest.h>

#include <string>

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
    }
}

} // namespace pokemon_rpg
