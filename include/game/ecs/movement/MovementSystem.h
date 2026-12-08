#pragma once

#include "engine/ecs/Registry.h"
#include "game/world/INavigationQuery.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "game/ecs/movement/FreeMovementComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "game/ecs/movement/MovementCapabilityComponent.h"

namespace MovementSystem
{
    // dt is the session's fixedDt (S11), so a frame hitch can't produce a
    // large step: GameClock caps the steps per frame instead.
    // A non-null input means id is the player: its velocity comes from input
    // and is zeroed on a blocked axis. Other entities keep their velocity.
    void update(Registry &registry, EntityID id, const INavigationQuery &navigation, float dt,
                const PlayerControlComponent *input = nullptr);
}