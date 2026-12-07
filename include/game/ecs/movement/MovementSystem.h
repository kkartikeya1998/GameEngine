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
    constexpr float kMaxFrameDt = 1.f / 20.f; // guards against tunneling through thin colliders on frame hitches

    void update(Registry &registry, EntityID id, const Map &map, float dt,
                const std::function<bool(const AABB &)> &isBlocked,
                const PlayerControlComponent *input = nullptr);

    bool mapBoundsCheck(const Map &map, const AABB &aabb);
}