#include "game/session/MapLinks.h"

#include <cstddef>
#include <format>
#include <map>
#include <optional>

#include "engine/assets/AssetDatabase.h"
#include "engine/logging/Logger.h"
#include "engine/utility/EngineExceptions.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/content/metadata/ItemMetadata.h"
#include "game/ecs/factories/WildPokemonFactory.h"
#include "game/world/MapParser.h"

namespace
{
    struct Checker
    {
        const MapDescription &map;
        const AssetDatabase &assets;
        std::vector<std::string> errors;

        void error(const std::string &where, const std::string &message)
        {
            errors.push_back(std::format("{}: {}: {}", map.source, where, message));
        }

        void archetype(const std::string &where, const std::string &id)
        {
            if (!assets.findArchetype(id))
                error(where, std::format("unknown archetype '{}'", id));
        }

        void interaction(const std::string &where, const std::optional<std::string> &id)
        {
            if (id && !assets.find<InteractionAssetMetadata>(*id))
                error(where, std::format("unknown interaction '{}'", *id));
        }
    };

    struct UnknownTile
    {
        int count = 0;
        int x = 0;
        int y = 0;
    };
}

namespace MapLinks
{
    std::vector<std::string> check(const MapDescription &map, const AssetDatabase &assets)
    {
        Checker c{map, assets, {}};

        // One message per unknown id (in id order), not one per tile.
        std::map<std::string, UnknownTile> unknownTiles;
        for (int y = 0; y < map.height; ++y)
            for (int x = 0; x < map.width; ++x)
            {
                const std::string &id = map.tiles[static_cast<std::size_t>(y * map.width + x)];
                if (assets.findRender(id))
                    continue;
                UnknownTile &tile = unknownTiles[id];
                if (tile.count++ == 0)
                {
                    tile.x = x;
                    tile.y = y;
                }
            }
        for (const auto &[id, tile] : unknownTiles)
            c.error("tiles", std::format("unknown render id '{}' ({} tile{}, first at ({},{}))", id, tile.count,
                                         tile.count == 1 ? "" : "s", tile.x, tile.y));

        for (std::size_t i = 0; i < map.objects.size(); ++i)
        {
            const std::string where = std::format("map_objects[{}]", i);
            c.archetype(where, map.objects[i].archetype);
            c.interaction(where, map.objects[i].interaction);
        }
        for (std::size_t i = 0; i < map.creatures.size(); ++i)
        {
            const std::string where = std::format("wild_pokemon[{}]", i);
            const std::string archetype = speciesArchetype(map.creatures[i].speciesId);
            if (!assets.findArchetype(archetype))
                c.error(where, std::format("unknown species {} (no archetype '{}')", map.creatures[i].speciesId,
                                           archetype));
            c.interaction(where, map.creatures[i].interaction);
        }
        for (std::size_t i = 0; i < map.items.size(); ++i)
        {
            const std::string where = std::format("item_pickups[{}]", i);
            c.archetype(where, map.items[i].archetype);
            if (!assets.find<ItemMetadata>(map.items[i].itemId))
                c.error(where, std::format("unknown item '{}'", map.items[i].itemId));
            c.interaction(where, map.items[i].interaction);
        }
        return std::move(c.errors);
    }

    void checkAll(const std::vector<MapRef> &maps, const AssetDatabase &assets)
    {
        std::vector<std::string> errors;
        for (const MapRef &ref : maps)
        {
            Result<MapDescription, AssetError> parsed = MapParser::parseFile(ref.path);
            if (!parsed)
            {
                errors.push_back(std::format("map {}: {}", ref.id, parsed.error().toString()));
                continue;
            }
            const MapDescription &map = parsed.value();
            if (map.id != ref.id)
                errors.push_back(std::format("{}: id {}, but the manifest lists the file as map {}", map.source,
                                             map.id, ref.id));
            std::vector<std::string> found = check(map, assets);
            errors.insert(errors.end(), found.begin(), found.end());
        }

        if (errors.empty())
        {
            LOG_INFO(std::format("MapLinks: {} map{} checked", maps.size(), maps.size() == 1 ? "" : "s"));
            return;
        }
        std::string message =
            std::format("MapLinks: {} content error{}:", errors.size(), errors.size() == 1 ? "" : "s");
        for (const std::string &e : errors)
            message += "\n  " + e;
        throw AssetLoadException(message);
    }
}
