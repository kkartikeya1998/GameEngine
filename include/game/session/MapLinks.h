#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "game/world/MapDescription.h"

class AssetDatabase;

// A map file and the id it must have.
struct MapRef
{
    int id = 0;
    std::filesystem::path path;
};

// ---------------------------------------------------------------------------
// MapLinks — the load-time check of the listed map files against the
// finalized asset database. It reports every reference MapSpawner would log
// and skip when the map spawns (D26): unknown tile render ids, archetypes,
// creature species, item ids and interaction overrides. MapSpawner keeps
// its guards; after this check they only matter for maps built in code.
// Only tests use it: the game loads scenes (SceneLibrary).
// ---------------------------------------------------------------------------
namespace MapLinks
{
    // One message per problem in `map`, each starting with map.source.
    std::vector<std::string> check(const MapDescription &map, const AssetDatabase &assets);

    // Parses every listed map, checks that its file's "id" is the listed id,
    // and check()s it. Throws AssetLoadException listing every problem.
    void checkAll(const std::vector<MapRef> &maps, const AssetDatabase &assets);
}
