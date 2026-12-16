#pragma once

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/world/INavigationQuery.h"

class Map;
class SpatialIndex;

// ---------------------------------------------------------------------------
// SessionNavigation — the session's INavigationQuery (D25). Tile questions go
// to the active Map; isBlocked goes to CollisionSystem::isAreaBlocked over the
// session's SpatialIndex and the registry (S29). It lives in session/ because world/ knows nothing about entities
// and may not include ecs/.
// ---------------------------------------------------------------------------
class SessionNavigation final : public INavigationQuery
{
public:
    SessionNavigation(const Map &map, const Registry &registry, const SpatialIndex &index)
        : map_(map), registry_(registry), index_(index) {}

    bool inBounds(const AABB &box) const override;
    bool isPassable(const AABB &box, Traversal traversal) const override;
    bool isBlocked(const AABB &box, EntityID self) const override;

private:
    // World's active map: World::replaceMap assigns it in place, so the
    // reference stays valid across map changes (World outlives this, GameSession).
    const Map &map_;
    // World's registry: a World member, declared before this in GameSession.
    const Registry &registry_;
    // The session's spatial index: a GameSession member declared before this.
    const SpatialIndex &index_;
};
