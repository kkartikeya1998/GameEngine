#pragma once
#include <map>
#include <string>
#include <vector>
#include "engine/ecs/SpawnContext.h"
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/world/Map.h"
#include "pokemon_rpg/world/SpawnPoint.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// Scene — one scene file (docs/04_assets/FORMAT.md §6), checked and compiled:
// entering it needs no JSON and can't fail. SceneParser makes it,
// SceneSpawner creates its entities. Positions are world pixels.
// ---------------------------------------------------------------------------
struct Scene
{
    struct Entity
    {
        std::string id; // unique in the scene; empty if the file gives none
        engine::ComponentDefs components; // the prefab's, with this placement's overrides
        engine::Vec2f position; // bottom centre
    };

    static constexpr const char *kDefaultSpawn = "default"; // every scene has it

    std::string id; // its file's path under scenes/, e.g. "route_1"
    std::string name; // for people
    Map map; // as authored; a session plays on a copy
    std::map<std::string, SpawnPoint> spawns; // always has kDefaultSpawn
    std::map<std::string, engine::FloatRect> areas; // named rectangles (D150); who names one decides what it is for
    std::vector<Entity> entities; // in file order
};

} // namespace pokemon_rpg
