#include "pokemon_rpg/ecs/presence/Presence.h"

#include <format>
#include <optional>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/logging/Logger.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/ecs/animation/FloatingTextSystem.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/interaction/WarpComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/FreeSpot.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"
#include "pokemon_rpg/ecs/presence/AwayComponent.h"
#include "pokemon_rpg/world/INavigationQuery.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;

namespace
{
    // Nobody saw the player outside them meanwhile, so an armed one would fire
    // at once on a player who stands there now.
    void disarm(Registry &registry, EntityID entity)
    {
        if (auto *interactable = registry.get<InteractableComponent>(entity))
            for (InteractableComponent::Option &option : interactable->options)
                option.contact.armed = false;
        if (auto *warp = registry.get<WarpComponent>(entity))
            warp->contact.armed = false;
    }
}

bool Presence::leave(Registry &registry, SpatialIndex &spatial, EntityID entity)
{
    const auto *position = registry.get<PositionComponent>(entity);
    if (!position)
        return false;
    registry.add<AwayComponent>(entity, AwayComponent{*position}); // another pool: `position` stays valid
    registry.remove<PositionComponent>(entity);
    spatial.remove(entity);
    FloatingTextSystem::removeMarkers(registry, entity);
    LOG_DEBUG(std::format("Presence: entity {} is away", entity.index));
    return true;
}

bool Presence::comeBack(Registry &registry, SpatialIndex &spatial, const INavigationQuery &navigation,
                        EntityID entity, float maxDistance)
{
    const auto *away = registry.get<AwayComponent>(entity);
    if (!away)
        return false;
    PositionComponent position = away->position;
    registry.remove<AwayComponent>(entity);

    const auto *collider = registry.get<CollisionComponent>(entity);
    if (collider && collider->solid) // one that isn't is in nobody's way
    {
        const auto *elevation = registry.get<ElevationComponent>(entity);
        const std::optional<Vec2f> spot = FreeSpot::nearest(
            navigation, *collider, {position.x, position.y}, entity,
            LocomotionRules::profileOf(registry, entity).passable, maxDistance, elevation ? elevation->z : 0.f);
        if (spot)
        {
            position.x = spot->x;
            position.y = spot->y;
        }
        else
            LOG_WARNING(std::format("Presence: no free spot for entity {}: it overlaps something", entity.index));
    }
    registry.add<PositionComponent>(entity, position);
    if (collider)
        spatial.insert(entity, collider->resolve(position.x, position.y));
    disarm(registry, entity);
    LOG_DEBUG(std::format("Presence: entity {} is back at ({}, {})", entity.index, position.x, position.y));
    return true;
}

} // namespace pokemon_rpg
