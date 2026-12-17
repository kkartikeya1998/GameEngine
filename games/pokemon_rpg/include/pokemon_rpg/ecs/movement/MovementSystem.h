#pragma once

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/world/INavigationQuery.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "pokemon_rpg/ecs/player/PlayerControlComponent.h"
#include "pokemon_rpg/ecs/movement/MovementCapabilityComponent.h"
#include "pokemon_rpg/ecs/movement/VerticalMotion.h"

namespace pokemon_rpg
{
namespace MovementSystem
{
    // One step of one mover, on three axes (docs/height, *The model* 4):
    // the take-off (an ElevationComponent and input->jumpRequested, or a kept
    // press), then x, then y, each against the volume at the entity's z, then
    // z: VerticalMotion::step over navigation.floorUnder where it ended up.
    // After x and y every solid box under the footprint is below the feet, so
    // coming down over one lands on its top and walking off a top falls. An
    // entity without an ElevationComponent moves at z = 0 and never leaves it.
    // A dashing entity is skipped (MoveMotionSystem moves it): its jump press
    // is dropped and its z waits.
    // dt is the session's fixedDt (S11), so a frame hitch can't produce a
    // large step: GameClock caps the steps per frame instead.
    // A non-null input means id is the player: its velocity comes from input
    // and is zeroed on a blocked axis. Other entities keep their velocity.
    void update(engine::Registry &registry, engine::EntityID id, const INavigationQuery &navigation,
                const VerticalMotion::Jump &jump, float dt, const PlayerControlComponent *input = nullptr);
}

} // namespace pokemon_rpg
