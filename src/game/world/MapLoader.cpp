#include "game/world/MapLoader.h"
#include "game/world/Map.h"
#include "engine/logging/Logger.h"
#include "game/ecs/npc/TileRestrictionComponent.h" // not actually being used
#include "game/ecs/factories/WildPokemonFactory.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"
#include "engine/ecs/EntityFactory.h"
#include "game/assets/AssetPaths.h"
#include "engine/utility/EngineExceptions.h"
#include "engine/assets/metadata/CollisionAssetMetadata.h"

#include "game/ecs/interaction/WorldItemComponent.h"
#include "game/ecs/interaction/InteractableComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"

#include <cmath>
#include <unordered_set>
#include <filesystem>
#include <fstream>

#include "external/json.hpp"

using json = nlohmann::json;

MapLoader::MapLoader(const AssetDatabase &assets, const EntityFactory &entities, const GameConfig &config)
    : MapLoader(assets, entities, config, Assets::MAPS)
{
}

MapLoader::MapLoader(const AssetDatabase &assets, const EntityFactory &entities, const GameConfig &config,
                     std::filesystem::path mapsDir)
    : assets_(assets), entities_(entities), tileSize_(config.tileSize), wildPokemonSpeed_(config.wildPokemonSpeed),
      mapsDir_(std::move(mapsDir))
{
    loadMetadata();
}

void MapLoader::loadMetadata()
{
    namespace fs = std::filesystem;

    maps_metadata_.clear();

    for (const auto &entry : fs::directory_iterator(mapsDir_))
    {
        if (entry.path().extension() != ".json")
            continue;

        if (entry.path().filename() == "object_metadata.json")
            continue;

        std::ifstream file(entry.path());
        if (!file)
            continue;

        json j;
        try
        {
            file >> j;
        }
        catch (const json::parse_error &e)
        {
            // One malformed map metadata file shouldn't prevent every other
            // map from being discovered — log and keep scanning.
            LOG_ERROR(std::format("MapLoader: malformed map metadata file {} — {}", entry.path().string(), e.what()));
            continue;
        }

        int id = j.value("id", -1);
        maps_metadata_.push_back({id, entry.path().string()});
    }
}

namespace
{
// Builds the map tiles and spawns the map's entities from parsed map JSON.
// Throws json::exception for a missing or mistyped key (loadInto adds the
// file context) and EngineException for an invalid map size.
void spawnFromJson(const AssetDatabase &assets, const EntityFactory &entities, Registry &registry, Map &map,
                   const json &j, const std::string &mapPath, float tileSize, float wildPokemonSpeed,
                   Random &random)
{
    const int width = j.at("width").get<int>();
    const int height = j.at("height").get<int>();
    if (width <= 0 || height <= 0)
        throw EngineException(std::format("MapLoader: map size {}x{} is not positive in {}", width, height, mapPath));
    LOG_INFO(std::format("Map loaded: {} ({}x{})", mapPath, width, height));
    map = Map(width, height, tileSize);

    // Optional player spawn in world pixels (D23). When present, x and y are required.
    if (j.contains("spawn"))
    {
        const json &spawn = j.at("spawn");
        map.setSpawn(SpawnPoint{spawn.at("x").get<float>(), spawn.at("y").get<float>()});
    }

    const json &tiles_json = j.at("tiles");

    if (tiles_json.size() != static_cast<std::size_t>(width * height))
    {
        throw EngineException("MapLoader: tile count does not match width * height in " + mapPath);
    }

    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            int flat = y * width + x;
            std::string typeName = tiles_json.at(static_cast<std::size_t>(flat)).get<std::string>();

            const RenderAssetMetadata *tileMeta = assets.findRender(typeName);
            if (!tileMeta)
            {
                // FIX: this used to dereference tileMeta unconditionally,
                // crashing on any typo'd tile id in map JSON. A bad tile is
                // recoverable — leave it blank (map.set_tile is simply
                // skipped) and keep loading the rest of the map. A visibly
                // blank tile is far easier to spot and fix in content than
                // a crash on load.
                LOG_ERROR(std::format("MapLoader: unknown tile render id '{}' at ({},{}) in {} — leaving tile blank",
                                      typeName, x, y, mapPath));
                continue;
            }

            Tile tile;

            const CollisionAssetMetadata *tileCollision = assets.findCollision(typeName);
            if (tileCollision)
            {
                if (tileCollision->data.solid)
                    tile.setTerrain(TerrainType::Wall);
                // Traversal modes (Water/Surfing) are game rules, not engine
                // collision data. Tiles keep Tile's default (Walking) until the
                // game registers its own tile-traversal metadata.
            }
            SpriteAssetComponent tileAsset(
                typeName,
                RenderLayer::Terrain,
                tileMeta->RenderData.renderScale);

            SpriteFrameComponent tileFrame(
                typeName,
                tileMeta->RenderData.texturePath,
                tileMeta->RenderData.textureRect,
                tileMeta->RenderData.sourceTileSize);

            tile.setSpriteAsset(tileAsset);
            tile.setSpriteFrame(tileFrame);
            map.set_tile(x, y, tile);
        }
    }

    if (j.contains("map_objects"))
    {
        for (const json &entry : j.at("map_objects"))
        {
            const std::string archetype = entry.at("type").get<std::string>();
            const float originX = entry.at("origin").at("x").get<float>();
            const float originY = entry.at("origin").at("y").get<float>();

            EntityID id = registry.create();
            Result<void, AssetError> result =
                entities.populate(registry, id, archetype, originX, originY, RenderLayer::Characters);
            if (!result)
            {
                LOG_ERROR(std::format("MapLoader: skipping map_object in {} — {}", mapPath, result.error().toString()));
                registry.destroy(id);
            }
        }
    }

    if (j.contains("wild_pokemon"))
    {
        for (const json &entry : j.at("wild_pokemon"))
        {
            const int speciesId = entry.at("speciesId").get<int>();
            int levelMin = entry.value("level_min", entry.value("level", 5));
            int levelMax = entry.value("level_max", levelMin);
            const int level = random.range(levelMin, levelMax); // levelMin when levelMax <= levelMin

            const float originX = entry.at("origin").at("x").get<float>();
            const float originY = entry.at("origin").at("y").get<float>();

            std::unordered_set<TileCoord, TileCoordHash> allowedTiles;
            if (entry.contains("allowedTiles"))
                for (const json &t : entry.at("allowedTiles"))
                    allowedTiles.insert(TileCoord{t.at("x").get<int>(), t.at("y").get<int>()});

            // NOT ADDRESSED: makeWildPokemon() has no error handling here,
            // and I don't have WildPokemon.cpp to know whether/how it can
            // fail on a bad speciesId — guessing its signature would break
            // the "never invent signatures" rule. Share that file and I'll
            // bring it in line with the same Result pattern.
            EntityID wildId = makeWildPokemon(registry, speciesId, level, originX, originY, entities, wildPokemonSpeed,
                                              std::move(allowedTiles));

            // Per-instance override: replaces whatever InteractableComponent the
            // archetype set, so only THIS map entry triggers the gift interaction —
            // other species1 spawns elsewhere keep the archetype default.
            if (entry.contains("giftInteraction"))
                registry.add<InteractableComponent>(wildId, entry.at("giftInteraction").get<std::string>());
        }
    }

    if (j.contains("item_pickups"))
    {
        for (const json &entry : j.at("item_pickups"))
        {
            const std::string archetype = entry.at("archetype").get<std::string>(); // visuals/collision only
            const std::string itemId = entry.at("itemId").get<std::string>();
            int quantity = entry.value("quantity", 1);
            const float originX = entry.at("origin").at("x").get<float>();
            const float originY = entry.at("origin").at("y").get<float>();

            EntityID id = registry.create();
            Result<void, AssetError> result =
                entities.populate(registry, id, archetype, originX, originY, RenderLayer::Characters);
            if (!result)
            {
                LOG_ERROR(std::format("MapLoader: skipping item_pickup '{}' in {} — {}", itemId, mapPath, result.error().toString()));
                registry.destroy(id);
                continue;
            }
            registry.add<WorldItemComponent>(id, itemId, quantity);
        }
    }
}
} // namespace

void MapLoader::loadInto(Registry &registry, Map &map, int mapId, Random &random) const
{
    LOG_INFO(std::format("Loading map ID: {}", mapId));
    std::string mapPath;

    for (const auto &meta : maps_metadata_)
    {
        if (meta.id == mapId)
        {
            mapPath = meta.path;
            break;
        }
    }

    if (mapPath.empty())
    {
        // Every map transition target comes from validated game logic, not
        // player-controllable input — a missing id here means the engine's
        // own state is inconsistent (a transition pointing at a map that
        // doesn't exist), not a piece of bad content a player can trigger.
        // Fatal rather than guessing a fallback map, which would silently
        // strand the player somewhere unintended.
        LOG_ERROR(std::format("Map ID {} not found in metadata", mapId));
        throw EngineException(std::format("MapLoader: map id {} not found", mapId));
    }

    LOG_DEBUG(std::format("Loading map file: {}", mapPath));
    std::ifstream file(mapPath);
    if (!file)
        throw EngineException("MapLoader: failed to open map file: " + mapPath);

    json j;
    try
    {
        file >> j;
    }
    catch (const json::parse_error &e)
    {
        throw EngineException(std::format("MapLoader: malformed map file {} — {}", mapPath, e.what()));
    }

    // Every required key is read with at(); a missing key or a wrong type
    // throws json::exception, which becomes an EngineException naming the
    // map file. Loading a map is a startup / transition failure, not
    // something to limp past.
    try
    {
        spawnFromJson(assets_, entities_, registry, map, j, mapPath, tileSize_, wildPokemonSpeed_, random);
    }
    catch (const json::exception &e)
    {
        throw EngineException(std::format("MapLoader: bad map file {} — {}", mapPath, e.what()));
    }
}
