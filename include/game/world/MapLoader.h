#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "game/world/Map.h"
#include "engine/ecs/Registry.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/EntityFactory.h"

struct MapMetadata {
    int id;
    std::string path;
};

class MapLoader {
public:
    // Scans the shipped maps folder (Assets::MAPS).
    MapLoader(const AssetDatabase& assets, const EntityFactory& entities);
    // Scans `mapsDir` instead (tests use fixture maps).
    MapLoader(const AssetDatabase& assets, const EntityFactory& entities, std::filesystem::path mapsDir);

    // Clears and repopulates `map` with tile data, and spawns map objects
    // + wild pokemon into `registry`. Caller (World) is responsible for
    // calling registry.clear() beforehand if a previous map's entities
    // need to go away first. Throws EngineException naming the map file
    // when the id is unknown, the file can't be read, or a required key is
    // missing or has the wrong type.
    void loadInto(Registry& registry, Map& map, int mapId) const;

private:
    const AssetDatabase& assets_;
    const EntityFactory& entities_;
    std::filesystem::path mapsDir_;
    std::vector<MapMetadata> maps_metadata_;

    void loadMetadata();
};