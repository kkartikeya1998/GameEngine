#include "pokemon_rpg/ecs/graphics/Picture.h"

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::DirectionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;

namespace
{
    // `from`'s T for `to`, if it has one. By a copy: the add may move the pool.
    template <typename T>
    void copy(Registry &registry, EntityID from, EntityID to)
    {
        if (const T *component = registry.get<T>(from))
        {
            const T value = *component;
            registry.add<T>(to, value);
        }
    }
}

EntityID Picture::of(Registry &registry, EntityID entity)
{
    if (!registry.has<PositionComponent>(entity) || !registry.has<SpriteAssetComponent>(entity) ||
        !registry.has<SpriteFrameComponent>(entity))
        return engine::NullEntity;
    const EntityID id = registry.create();
    copy<PositionComponent>(registry, entity, id);
    copy<DirectionComponent>(registry, entity, id);
    copy<ElevationComponent>(registry, entity, id);
    copy<SpriteAssetComponent>(registry, entity, id);
    copy<SpriteFrameComponent>(registry, entity, id);
    return id;
}

AABB Picture::footprintOf(const Registry &registry, EntityID entity)
{
    const auto *position = registry.get<PositionComponent>(entity);
    if (!position)
        return {};
    const auto *collider = registry.get<CollisionComponent>(entity);
    return collider ? collider->resolve(position->x, position->y) : AABB{position->x, position->y, 0.f, 0.f};
}

} // namespace pokemon_rpg
