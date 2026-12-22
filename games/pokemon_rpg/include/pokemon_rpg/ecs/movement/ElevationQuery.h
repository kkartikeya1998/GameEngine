#pragma once
#include "engine/ecs/EntityID.h"
#include "engine/ecs/Registry.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
// How high somebody is, for whoever needs only that (docs/21_physics, D235). Pure.
namespace ElevationQuery
{
    // The z of its feet, world px above the map's ground: its ElevationComponent's, 0
    // without one (a prop, an item).
    inline float zOf(const engine::Registry &registry, engine::EntityID id)
    {
        const auto *elevation = registry.get<ElevationComponent>(id);
        return elevation ? elevation->z : 0.f;
    }
}

} // namespace pokemon_rpg
