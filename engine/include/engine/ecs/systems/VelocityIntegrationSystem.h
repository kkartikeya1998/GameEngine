#pragma once
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"

namespace engine
{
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
    registry.each<VelocityComponent, PositionComponent>(
        [&registry, dt](EntityID id, const VelocityComponent &vel, PositionComponent &pos)
    {
        if ((registry.has<Exclude>(id) || ...))
            return;

        pos.x += vel.vx * dt;
        pos.y += vel.vy * dt;
    });
}

}

} // namespace engine
