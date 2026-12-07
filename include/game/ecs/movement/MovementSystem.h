#pragma once

#include <functional>

#include "engine/ecs/Registry.h"
#include "game/world/Map.h"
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
    void update(Registry &registry, EntityID id, const Map &map, float dt,
                const std::function<bool(const AABB &)> &isBlocked,
                const PlayerControlComponent *input = nullptr);

    bool mapBoundsCheck(const Map &map, const AABB &aabb);
}