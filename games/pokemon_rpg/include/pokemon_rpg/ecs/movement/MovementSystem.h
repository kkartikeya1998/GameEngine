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

namespace pokemon_rpg
{
namespace MovementSystem
{
    // dt is the session's fixedDt (S11), so a frame hitch can't produce a
    // large step: GameClock caps the steps per frame instead.
    // A non-null input means id is the player: its velocity comes from input
    // and is zeroed on a blocked axis. Other entities keep their velocity.
    void update(engine::Registry &registry, engine::EntityID id, const INavigationQuery &navigation, float dt,
                const PlayerControlComponent *input = nullptr);
}

} // namespace pokemon_rpg
