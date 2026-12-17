// Tests for ActorRules (pokemon_rpg/ecs/actor/ActorRules.h): what an actor's
// state forbids, from its dash and its elevation (docs/actor_state, M01, D93).
#include <doctest/doctest.h>

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/battle/DashComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::Registry;

namespace
{
    ElevationComponent airborne()
    {
        ElevationComponent elevation;
        elevation.z = 10.f;
        elevation.mode = Airborne{0.f, 100.f, 0.1f};
        return elevation;
    }
}

TEST_SUITE("ActorRules")
{
    TEST_CASE("an entity with neither a dash nor an elevation is free")
    {
        Registry registry;
        const EntityID id = registry.create();
        const ActorConstraints constraints = ActorRules::constraintsOf(registry, id);
        CHECK_FALSE(constraints.motionDriven);
        CHECK(constraints.actionStart == ActionRefusal::None);
        CHECK(constraints.canStartAction());
    }

    TEST_CASE("a grounded creature is free")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<ElevationComponent>(id);
        const ActorConstraints constraints = ActorRules::constraintsOf(registry, id);
        CHECK_FALSE(constraints.motionDriven);
        CHECK(constraints.canStartAction());
    }

    TEST_CASE("a dashing entity is motion-driven and busy")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<ElevationComponent>(id);
        registry.add<DashComponent>(id);
        const ActorConstraints constraints = ActorRules::constraintsOf(registry, id);
        CHECK(constraints.motionDriven);
        CHECK(constraints.actionStart == ActionRefusal::Busy);
        CHECK_FALSE(constraints.canStartAction());
    }

    TEST_CASE("an airborne creature can't start a move but still moves itself (D85)")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<ElevationComponent>(id, airborne());
        const ActorConstraints constraints = ActorRules::constraintsOf(registry, id);
        CHECK_FALSE(constraints.motionDriven);
        CHECK(constraints.actionStart == ActionRefusal::Airborne);
    }

    TEST_CASE("busy wins over airborne")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<ElevationComponent>(id, airborne());
        registry.add<DashComponent>(id);
        const ActorConstraints constraints = ActorRules::constraintsOf(registry, id);
        CHECK(constraints.motionDriven);
        CHECK(constraints.actionStart == ActionRefusal::Busy);
    }

    TEST_CASE("the rules follow the state: a finished dash frees the entity")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<DashComponent>(id);
        REQUIRE(ActorRules::constraintsOf(registry, id).motionDriven);
        registry.remove<DashComponent>(id);
        CHECK_FALSE(ActorRules::constraintsOf(registry, id).motionDriven);
        CHECK(ActorRules::constraintsOf(registry, id).canStartAction());
    }
}

} // namespace pokemon_rpg
