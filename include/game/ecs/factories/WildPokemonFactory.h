#pragma once

#include <string>
#include <unordered_set>

#include "engine/ecs/EntityID.h"
#include "game/ecs/npc/TileRestrictionComponent.h"

class EntityFactory;
class Registry;

// The archetype a creature of `speciesId` is built from: "species<speciesId>".
std::string speciesArchetype(int speciesId);

// Creates a wild creature from the speciesArchetype(speciesId) archetype plus
// movement, wander AI and its species/level. A non-empty `allowedTiles`
// restricts where it may wander.
EntityID makeWildPokemon(
    Registry &registry, int speciesId, int level, float x, float y,
    const EntityFactory &entities,
    float wanderSpeed, // GameConfig::wildPokemonSpeed
    std::unordered_set<TileCoord, TileCoordHash> allowedTiles = {});
