#pragma once

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/world/INavigationQuery.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "pokemon_rpg/ecs/movement/VerticalMotion.h"

namespace pokemon_rpg
{
namespace MovementSystem
{
    // One step of one mover, the player and the AI alike (docs/11_actor_state,
    // M03a), on three axes (docs/10_height, *The model* 4): the take-off (an
    // ElevationComponent and its intent's jump press, or a kept press, when
    // ActorRules allows a jump), then x, then y, each against the volume at
    // the entity's z, then z over navigation.floorUnder where it ended up, by
    // its locomotion profile's model: VerticalMotion::step (ballistic), or
    // VerticalMotion::hover at LocomotionRules::hoverHeightOf (a flyer, D111:
    // hover.height, hover.battleHeight in a battle, 0 while landing).
    // After x and y every solid box under the footprint is below the feet, so
    // coming down over one lands on its top and walking off a top falls. An
    // entity without an ElevationComponent moves at z = 0 and never leaves it.
    // Its velocity is its ActorIntentComponent's move (scaled down to length
    // 1) times its FreeMovementComponent's speed (times the sprint multiplier
    // while it sprints), zeroed on a blocked axis; its MovementStateComponent
    // is Idle if it didn't walk, else Sprinting or Walking. A hurt one doesn't walk: it
    // goes by its Hurt's push (D240) under the same rules, with velocity 0. The tiles it may
    // cross are its locomotion profile's (LocomotionRules, D109). Without an intent
    // or a FreeMovementComponent it does nothing. A motion-driven entity
    // (ActorRules: a dash) is skipped (MoveMotionSystem moves it): its jump
    // press is dropped and its z waits.
    // dt is the session's fixedDt (S11), so a frame hitch can't produce a
    // large step: GameClock caps the steps per frame instead.
    void update(engine::Registry &registry, engine::EntityID id, const INavigationQuery &navigation,
                const VerticalMotion::Jump &jump, const VerticalMotion::Hover &hover, float dt);
}

} // namespace pokemon_rpg
