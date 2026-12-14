#pragma once

#include "engine/ecs/Registry.h"
#include "game/world/Map.h"
#include "game/world/MapDescription.h"

class AssetDatabase;
class EntityFactory;
class Random;

// ---------------------------------------------------------------------------
// MapSpawner — turns a MapDescription into a Map and entities. Bad content is
// logged (ERROR) and skipped, never fatal: an unknown tile render id, or one
// with another image than the map's first tile, leaves a blank tile, an unknown archetype skips that entity (an unknown creature
// species still spawns, without visuals), and an unknown interaction id
// leaves the entity without the override.
// ---------------------------------------------------------------------------
namespace MapSpawner
{
    // A map with one layer, whose tileset is made of the render metadata that
    // the map's tile names refer to. A tile is a Wall when its collision
    // metadata is solid.
    Map buildMap(const MapDescription &map, const AssetDatabase &assets, float tileSize);

    // Spawns objects, wild creatures (levels rolled with `random`, in file
    // order) and item pickups into `registry`. A placed entity's
    // `interaction` replaces whatever its archetype set. Every placed
    // interactable gets the targetKey "<map id>/<list>/<index in the list>"
    // (lists: map_objects, wild_pokemon, item_pickups), e.g. "1/wild_pokemon/0".
    void spawnEntities(const MapDescription &map, Registry &registry, const AssetDatabase &assets,
                       const EntityFactory &entities, float wildCreatureSpeed, Random &random);
}
