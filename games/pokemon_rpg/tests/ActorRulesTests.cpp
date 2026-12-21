// Tests for ActorRules (pokemon_rpg/ecs/actor/ActorRules.h): what an actor's
// state forbids, from its action and its elevation (docs/11_actor_state, M01, M02, D93).
#include <doctest/doctest.h>

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"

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

    // An ActionComponent using a dash.
    ActionComponent dashing() { return ActionComponent{UsingMove{{}, "walk", DashState{}}, std::nullopt}; }

    // An ActionComponent hurt for a while.
    ActionComponent hurt() { return ActionComponent{Hurt{0.2f}, std::nullopt}; }
}

TEST_SUITE("ActorRules")
{
    TEST_CASE("an entity with neither an action nor an elevation is free")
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
        registry.add<ActionComponent>(id); // Ready
        const ActorConstraints constraints = ActorRules::constraintsOf(registry, id);
        CHECK_FALSE(constraints.motionDriven);
        CHECK(constraints.canStartAction());
    }

    TEST_CASE("a dashing entity is motion-driven and busy")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<ElevationComponent>(id);
        registry.add<ActionComponent>(id, dashing());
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

    TEST_CASE("a hurt entity is move-locked, not motion-driven, and refused as Hurt (D105)")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<ElevationComponent>(id);
        registry.add<ActionComponent>(id, hurt());
        const ActorConstraints constraints = ActorRules::constraintsOf(registry, id);
        CHECK(constraints.moveLocked);
        CHECK_FALSE(constraints.motionDriven); // its z still falls
        CHECK(constraints.actionStart == ActionRefusal::Hurt);
        CHECK_FALSE(constraints.canStartAction());
    }

    TEST_CASE("hurt wins over airborne - a dash and Ready are not move-locked")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<ElevationComponent>(id, airborne());
        registry.add<ActionComponent>(id, hurt());
        CHECK(ActorRules::constraintsOf(registry, id).actionStart == ActionRefusal::Hurt);
        CHECK(ActorRules::constraintsOf(registry, id).moveLocked);

        registry.get<ActionComponent>(id)->state = Ready{};
        CHECK_FALSE(ActorRules::constraintsOf(registry, id).moveLocked);
        CHECK(ActorRules::constraintsOf(registry, id).actionStart == ActionRefusal::Airborne);
        registry.get<ActionComponent>(id)->state = dashing().state;
        CHECK_FALSE(ActorRules::constraintsOf(registry, id).moveLocked);
    }

    TEST_CASE("busy wins over airborne")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<ElevationComponent>(id, airborne());
        registry.add<ActionComponent>(id, dashing());
        const ActorConstraints constraints = ActorRules::constraintsOf(registry, id);
        CHECK(constraints.motionDriven);
        CHECK(constraints.actionStart == ActionRefusal::Busy);
    }

    TEST_CASE("the rules follow the state: a finished dash frees the entity")
    {
        Registry registry;
        const EntityID id = registry.create();
        registry.add<ActionComponent>(id, dashing());
        REQUIRE(ActorRules::constraintsOf(registry, id).motionDriven);
        ActorAction::finish(*registry.get<ActionComponent>(id));
        CHECK_FALSE(ActorRules::constraintsOf(registry, id).motionDriven);
        CHECK(ActorRules::constraintsOf(registry, id).canStartAction());
    }

    TEST_CASE("a jump is allowed on foot, not flying, hurt or dashing (D113)")
    {
        Registry registry;
        const EntityID walker = registry.create();
        registry.add<ElevationComponent>(walker);
        registry.add<ActionComponent>(walker);
        CHECK(ActorRules::constraintsOf(registry, walker).jumpAllowed); // no LocomotionComponent: on foot
        registry.add<LocomotionComponent>(walker);
        CHECK(ActorRules::constraintsOf(registry, walker).jumpAllowed);

        registry.get<ActionComponent>(walker)->state = hurt().state;
        CHECK_FALSE(ActorRules::constraintsOf(registry, walker).jumpAllowed);
        registry.get<ActionComponent>(walker)->state = dashing().state;
        CHECK_FALSE(ActorRules::constraintsOf(registry, walker).jumpAllowed);

        const EntityID flyer = registry.create();
        registry.add<ElevationComponent>(flyer);
        registry.add<ActionComponent>(flyer);
        registry.add<LocomotionComponent>(flyer, Flying{}, LocomotionKinds{LocomotionKind::Flying});
        const ActorConstraints constraints = ActorRules::constraintsOf(registry, flyer);
        CHECK_FALSE(constraints.jumpAllowed);
        CHECK_FALSE(constraints.moveLocked); // it still flies where it likes
        CHECK(constraints.canStartAction()); // grounded here
    }

    TEST_CASE("a hoverer may start a move: Airborne is an arc only (D114)")
    {
        Registry registry;
        const EntityID id = registry.create();
        auto &elevation = registry.add<ElevationComponent>(id);
        elevation.z = 12.f;
        elevation.mode = Hovering{12.f, 0.f};
        registry.add<ActionComponent>(id);
        registry.add<LocomotionComponent>(id, Flying{}, LocomotionKinds{LocomotionKind::Flying});
        CHECK(ActorRules::constraintsOf(registry, id).canStartAction());
    }

    TEST_CASE("casting, and blowing a cone, is busy, but its user walks - it can't jump")
    {
        ConeState blowing;
        blowing.blowing = true;
        for (const MotionState &motion : {MotionState{WaveState{}}, MotionState{ProjectileState{}}, MotionState{BurstState{}},
                                          MotionState{ConeState{}}, MotionState{blowing}})
        {
            Registry registry;
            const EntityID id = registry.create();
            registry.add<ActionComponent>(id, ActionComponent{UsingMove{{}, "attack", motion}, std::nullopt});
            const ActorConstraints constraints = ActorRules::constraintsOf(registry, id);
            CHECK_FALSE(constraints.motionDriven);
            CHECK_FALSE(constraints.moveLocked);
            CHECK_FALSE(constraints.jumpAllowed);
            CHECK(constraints.actionStart == ActionRefusal::Busy);
        }
    }

    TEST_CASE("the dash's locks: it drives its user's motion, but not in the windup")
    {
        DashState windingUp;
        windingUp.phase = DashPhase::Windup;
        CHECK_FALSE(ActorRules::locksOf(windingUp).motionDriven);
        CHECK(ActorRules::locksOf(DashState{}).motionDriven);
    }
}

} // namespace pokemon_rpg
