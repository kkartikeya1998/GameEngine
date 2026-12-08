#pragma once

#include "engine/ecs/Registry.h"
#include "game/world/INavigationQuery.h"

class Map;

// ---------------------------------------------------------------------------
// SessionNavigation — the session's INavigationQuery (D25). Tile questions go
// to the active Map; isBlocked goes to CollisionSystem::isAreaBlocked over the
// registry. It lives in session/ because world/ knows nothing about entities
// and may not include ecs/.
// ---------------------------------------------------------------------------
class SessionNavigation final : public INavigationQuery
{
public:
    SessionNavigation(const Map &map, Registry &registry) : map_(map), registry_(registry) {}

    bool inBounds(const AABB &box) const override;
    bool isPassable(const AABB &box, Traversal traversal) const override;
    bool isBlocked(const AABB &box, EntityID self) const override;

private:
    // World's active map: World::loadMap replaces its contents in place, so the
    // reference stays valid across map changes (World outlives this, GameSession).
    const Map &map_;
    // World's registry: a World member, declared before this in GameSession.
    Registry &registry_;
};
