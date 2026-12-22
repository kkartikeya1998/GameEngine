#pragma once

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/world/INavigationQuery.h"

namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{
class Map;
struct BattleBounds;

// ---------------------------------------------------------------------------
// SessionNavigation — the session's INavigationQuery (D25). Tile questions go
// to the active Map; isBlocked and floorUnder go to CollisionQuery's
// isAreaBlocked and supportUnder over the session's SpatialIndex and the registry
// (S29); isBlocked also to the edge of a battle's field (BattleBounds, D149).
// floorUnder adds how deep the support is drawn (D237): its spriteDepth, or its
// position's y without a sprite. It
// lives in session/ because world/ knows nothing about entities and may not
// include ecs/.
// ---------------------------------------------------------------------------
class SessionNavigation final : public INavigationQuery
{
public:
    // Without `bounds` there is never an edge.
    SessionNavigation(const Map &map, const engine::Registry &registry, const engine::SpatialIndex &index,
                      const BattleBounds *bounds = nullptr)
        : map_(map), registry_(registry), index_(index), bounds_(bounds) {}

    bool inBounds(const engine::AABB &box) const override;
    bool isPassable(const engine::AABB &box, Traversal traversal) const override;
    bool isBlocked(const engine::Volume &volume, engine::EntityID self) const override;
    bool isStepBlocked(const engine::Volume &from, const engine::Volume &to, engine::EntityID self) const override;
    Floor floorUnder(const engine::Volume &volume, engine::EntityID self) const override;

private:
    // World's active map: World::replaceMap assigns it in place, so the
    // reference stays valid across map changes (World outlives this, GameSession).
    const Map &map_;
    // World's registry: a World member, declared before this in GameSession.
    const engine::Registry &registry_;
    // The session's spatial index: a GameSession member declared before this.
    const engine::SpatialIndex &index_;
    // The session's battle edge, or null: a GameSession member declared before this.
    const BattleBounds *bounds_;
};

} // namespace pokemon_rpg
