#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/physics/Boxes.h"
#include "engine/physics/SpatialIndex.h"
#include "pokemon_rpg/ecs/collision/BodyRules.h"
#include "pokemon_rpg/ecs/movement/ElevationQuery.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::SpatialIndex;
using engine::Volume;
using engine::kUnbounded;
namespace Boxes = engine::Boxes;

namespace CollisionQuery {

std::optional<Volume> bodyOf(const Registry& registry, EntityID id)
{
    const auto* position = registry.get<PositionComponent>(id);
    if (!position)
        return std::nullopt;
    return Boxes::volumeOf(registry.get<CollisionComponent>(id), position->x, position->y,
                           ElevationQuery::zOf(registry, id));
}

bool isAreaBlocked(const Registry& registry, const SpatialIndex& index, const Volume& volume, EntityID self,
                   const Volume* from)
{
    return index.query(volume.footprint, [&](EntityID id) {
        if (id == self)
            return false;
        const auto* collision = registry.get<CollisionComponent>(id);
        const auto* position = registry.get<PositionComponent>(id);
        if (!collision || !position || !collision->solid)
            return false; // destroyed since the rebuild, or a trigger (ground items, warps): never blocks
        const Volume other = Boxes::volumeOf(*collision, position->x, position->y, ElevationQuery::zOf(registry, id));
        if (!volume.intersects(other) || BodyRules::passEachOther(registry, self, id))
            return false;
        return !(from && BodyRules::isMover(registry, id) && from->intersects(other));
    });
}

Support supportUnder(const Registry& registry, const SpatialIndex& index, const Volume& volume, EntityID self)
{
    Support support; // the ground: a top must be above it to count
    index.query(volume.footprint, [&](EntityID id) {
        if (id == self)
            return false;
        const auto* collision = registry.get<CollisionComponent>(id);
        const auto* position = registry.get<PositionComponent>(id);
        if (!collision || !position || !BodyRules::canStandOn(registry, id))
            return false;
        const Volume box = Boxes::volumeOf(*collision, position->x, position->y, ElevationQuery::zOf(registry, id));
        const float top = box.span.top;
        // Unbounded boxes have no top to stand on; a top above the feet is in the way, not under them.
        if (top == kUnbounded || top > volume.span.bottom || !volume.footprint.intersects(box.footprint))
            return false;
        if (top > support.top)
            support = Support{id, top};
        return false;
    });
    return support;
}

}

} // namespace pokemon_rpg
