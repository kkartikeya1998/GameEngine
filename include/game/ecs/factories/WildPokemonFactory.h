#pragma once

#include <unordered_set>

#include "engine/ecs/EntityID.h"
#include "game/ecs/npc/TileRestrictionComponent.h"

class EntityFactory;
class Registry;

// Creates a wild creature from the "species<speciesId>" archetype plus
// movement, wander AI and its species/level. A non-empty `allowedTiles`
// restricts where it may wander.
EntityID makeWildPokemon(
    Registry &registry, int speciesId, int level, float x, float y,
    const EntityFactory &entities,
    float wanderSpeed, // GameConfig::wildPokemonSpeed
    std::unordered_set<TileCoord, TileCoordHash> allowedTiles = {});
