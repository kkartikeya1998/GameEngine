#pragma once

#include <optional>
#include <string>
#include <vector>

#include "game/world/SpawnPoint.h"

// ---------------------------------------------------------------------------
// MapDescription — one map file as plain data (MapParser's output). No
// entities and no asset lookups: MapSpawner (session/) resolves the ids.
// Positions are world pixels; `interaction` overrides the archetype's
// interaction for that one placed entity.
// ---------------------------------------------------------------------------

struct MapPosition
{
    float x = 0.f;
    float y = 0.f;
};

struct MapTileCoord
{
    int x = 0;
    int y = 0;
};

// "map_objects": an entity built from an archetype.
struct PlacedObject
{
    std::string archetype;
    MapPosition origin;
    std::optional<std::string> interaction;
};

// "wild_pokemon": a wandering creature of species `speciesId`. Its level is
// rolled in [levelMin, levelMax] when spawned.
struct PlacedCreature
{
    int speciesId = 0;
    int levelMin = 5;
    int levelMax = 5;
    MapPosition origin;
    std::vector<MapTileCoord> allowedTiles; // empty = anywhere
    std::optional<std::string> interaction;
};

// "item_pickups": `quantity` of `itemId`, drawn and collided as `archetype`.
struct PlacedItem
{
    std::string archetype;
    std::string itemId;
    int quantity = 1;
    MapPosition origin;
    std::optional<std::string> interaction;
};

struct MapDescription
{
    std::string source; // the file it came from, for messages
    int id = 0;
    int width = 0;      // tiles, > 0
    int height = 0;     // tiles, > 0
    std::vector<std::string> tiles; // width * height render ids, row-major
    std::optional<SpawnPoint> spawn;
    std::vector<PlacedObject> objects;
    std::vector<PlacedCreature> creatures;
    std::vector<PlacedItem> items;
};
