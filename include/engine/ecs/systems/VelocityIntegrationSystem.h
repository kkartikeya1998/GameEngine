#pragma once
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"

// Unconditional dx/dy integration for entities that just drift — no
// collision, no map bounds, no direction/movement-state bookkeeping.
// It is the generic registry-sweep for anything with a Position+Velocity
// pair (floating text, particles, simple projectiles that don't need
// collision response).
//
// Entities that have any of the Exclude components are skipped: the game
// passes the components of entities it moves itself (e.g. with collision),
// so they aren't integrated twice.
namespace VelocityIntegrationSystem {

template <typename... Exclude>
inline void update(Registry &registry, float dt)
{
    for (EntityID id : registry.view<VelocityComponent, PositionComponent>())
    {
        if ((registry.get<Exclude>(id) || ...))
            continue;

        auto &vel = *registry.get<VelocityComponent>(id);
        auto &pos = *registry.get<PositionComponent>(id);
        pos.x += vel.vx * dt;
        pos.y += vel.vy * dt;
    }
}

}
