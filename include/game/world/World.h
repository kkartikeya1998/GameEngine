#pragma once

#include <filesystem>

#include "game/world/Map.h"
#include "game/world/MapLoader.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/Registry.h"

struct GameConfig;
class Random;

class World
{
public:
    World(const AssetDatabase& assets, const EntityFactory& entities, const GameConfig& config);
    // Loads maps from `mapsDir` instead of the game's maps folder (tests use fixture maps).
    World(const AssetDatabase& assets, const EntityFactory& entities, const GameConfig& config,
          std::filesystem::path mapsDir);

    const Map& getActiveMap() const { return active_map_; }
    Registry& registry() { return registry_; }
    const Registry& registry() const { return registry_; }

    // Clears the registry (every EntityID becomes invalid) and loads mapId.
    void loadMap(int mapId, Random& random);

private:
    MapLoader loader_;
    Registry registry_;
    Map active_map_; // 1x1 placeholder until the first loadMap(); MapLoader replaces it
};