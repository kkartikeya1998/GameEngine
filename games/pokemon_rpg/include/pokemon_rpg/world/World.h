#pragma once

#include "engine/ecs/Registry.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// World — the session's entities and its active map. Knows nothing about map
// files or spawning: GameSession copies the map of a Scene and spawns its
// entities (SceneSpawner).
// ---------------------------------------------------------------------------
class World
{
public:
    // Starts with a 1x1 placeholder map until the first replaceMap().
    explicit World(float tileSize) : active_map_(1, 1, tileSize) {}

    const Map& getActiveMap() const { return active_map_; }
    engine::Registry& registry() { return registry_; }
    const engine::Registry& registry() const { return registry_; }

    // Clears the registry (every EntityID becomes invalid) and makes `map` the
    // active map. The Map object is assigned in place, so references to
    // getActiveMap() stay valid (SessionContext, SessionNavigation rely on it).
    void replaceMap(Map map)
    {
        registry_.clear();
        active_map_ = std::move(map);
    }

private:
    engine::Registry registry_;
    Map active_map_;
};

} // namespace pokemon_rpg
