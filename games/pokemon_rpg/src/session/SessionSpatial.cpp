#include "pokemon_rpg/session/SessionSpatial.h"

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/physics/SpatialIndex.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::SpatialIndex;

namespace SessionSpatial
{
    std::optional<AABB> boxOf(const Registry &registry, EntityID id, float tileSize)
    {
        const auto *pos = registry.get<PositionComponent>(id);
        if (!pos)
            return std::nullopt;
        if (const auto *collision = registry.get<CollisionComponent>(id))
            return collision->resolve(pos->x, pos->y);
        if (registry.has<WorldItemComponent>(id))
            return AABB{pos->x, pos->y, tileSize, tileSize};
        return std::nullopt;
    }

    void rebuild(SpatialIndex &index, const Registry &registry, const Map &map)
    {
        const int cols = map.getWidth() > 0 ? map.getWidth() : 1;
        const int rows = map.getHeight() > 0 ? map.getHeight() : 1;
        if (index.cols() != cols || index.rows() != rows || index.cellSize() != map.getTileSize())
            index.reset(cols, rows, map.getTileSize());
        else
            index.clear();

        registry.each<PositionComponent>([&](EntityID id, const PositionComponent &)
        {
            if (auto box = boxOf(registry, id, map.getTileSize()))
                index.insert(id, *box);
        });
    }

    void reindex(SpatialIndex &index, const Registry &registry, EntityID id, float tileSize)
    {
        if (auto box = boxOf(registry, id, tileSize))
            index.insert(id, *box);
        else
            index.remove(id);
    }
}

} // namespace pokemon_rpg
