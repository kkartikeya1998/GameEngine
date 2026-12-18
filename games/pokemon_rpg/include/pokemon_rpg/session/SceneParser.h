#pragma once
#include <string>
#include <vector>
#include "engine/utility/Result.h"
#include "external/json.hpp"
#include "pokemon_rpg/session/Scene.h"

namespace engine { class AssetDatabase; }
namespace engine { class PrefabLibrary; }

namespace pokemon_rpg
{

// ---------------------------------------------------------------------------
// SceneParser — turns the JSON of one scene file into a Scene. Strict: unknown
// keys, unknown prefabs or tilesets, bad overrides, tile rows that don't fit
// the size, repeated ids, an interactable entity without an id, and an area that
// leaves the scene or is smaller than 3x2 tiles are errors.
// Once everything else is right, the swarms are checked: each names wanderers of
// the scene without allowedTiles, in one swarm only (creatures if the swarm
// fights together), and its territory lies in the scene. So are the teams: each
// names an area of the scene, and its leader stands beside it.
// Tiles become world pixels with AssetDatabase::tileSize().
// ---------------------------------------------------------------------------
namespace SceneParser
{
    // On failure the error lists every problem as "<path>: <message>", e.g.
    // "entities[2].at: required key is missing". `assets` must be finalized.
    engine::Result<Scene, std::vector<std::string>> parse(const nlohmann::json &document, const std::string &id,
                                                  const engine::PrefabLibrary &prefabs, const engine::AssetDatabase &assets);
}

} // namespace pokemon_rpg
