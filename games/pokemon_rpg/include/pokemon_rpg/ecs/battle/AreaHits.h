#pragma once
#include <algorithm>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/MovePath.h"
#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/world/Volume.h"

namespace pokemon_rpg
{
// The hits of a move that covers an area and is held up by what stands in it (a burst,
// a cone).
namespace AreaHits
{
    // The top pixel of what reaches from z up to `height` above it: only a prop as high
    // as that is in its way, it passes over a lower one.
    inline ZSpan topOf(float z, float height) { return ZSpan{z + std::max(0.f, height - 1.f), z + height}; }

    // One MoveHit for every combatant `area` (with `attacker`, `side`, `move`, `z` and
    // `hit`) hits now and hasn't hit before: an opponent whose footprint `covers` (an
    // AABB), whose span overlaps the `height` above the area's z, and whose middle no
    // wall or prop parts from `source`.
    template <typename TArea, typename Covers>
    void collect(const engine::Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial,
                 TArea &area, float height, engine::Vec2f source, std::vector<MoveHit> &hits, Covers covers)
    {
        const ZSpan span{area.z, area.z + height};
        registry.each<CombatantComponent, engine::PositionComponent, engine::CollisionComponent>(
            [&](engine::EntityID id, const CombatantComponent &combatant, const engine::PositionComponent &at,
                const engine::CollisionComponent &box)
        {
            if (combatant.side == area.side || std::ranges::find(area.hit, id) != area.hit.end())
                return;
            const auto *elevation = registry.get<ElevationComponent>(id);
            const Volume target = CollisionQuery::volumeOf(box, at.x, at.y, elevation ? elevation->z : 0.f);
            if (!target.span.overlaps(span) || !covers(target.footprint))
                return;
            const engine::Vec2f middle{target.footprint.x + target.footprint.width / 2.f,
                                       target.footprint.y + target.footprint.height / 2.f};
            if (!MovePath::isClear(registry, navigation, spatial, topOf(area.z, height), source, middle))
                return;
            area.hit.push_back(id);
            hits.push_back(MoveHit{area.attacker, id, area.move});
        });
    }
}

} // namespace pokemon_rpg
