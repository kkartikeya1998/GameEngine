#include "game/world/MapParser.h"

#include <format>
#include <fstream>
#include <stdexcept>
#include <string>

#include "external/json.hpp"

using json = nlohmann::json;

namespace
{
    // A schema rule json::exception doesn't cover (size, tile count, keys).
    struct SchemaError : std::runtime_error
    {
        using std::runtime_error::runtime_error;
    };

    MapPosition readOrigin(const json &entry)
    {
        const json &origin = entry.at("origin");
        return MapPosition{origin.at("x").get<float>(), origin.at("y").get<float>()};
    }

    // "interaction", or the older name "giftInteraction" (shipped maps use it).
    std::optional<std::string> readInteraction(const json &entry)
    {
        const bool hasInteraction = entry.contains("interaction");
        const bool hasGift = entry.contains("giftInteraction");
        if (hasInteraction && hasGift)
            throw SchemaError("an entry has both \"interaction\" and \"giftInteraction\"");
        if (hasInteraction)
            return entry.at("interaction").get<std::string>();
        if (hasGift)
            return entry.at("giftInteraction").get<std::string>();
        return std::nullopt;
    }

    // Throws json::exception or SchemaError; parseFile turns both into AssetError.
    MapDescription describe(const json &j, std::string source)
    {
        MapDescription map;
        map.source = std::move(source);
        map.id = j.at("id").get<int>();
        map.width = j.at("width").get<int>();
        map.height = j.at("height").get<int>();
        if (map.width <= 0 || map.height <= 0)
            throw SchemaError(std::format("map size {}x{} is not positive", map.width, map.height));

        // Optional player spawn (D23). When present, x and y are required.
        if (j.contains("spawn"))
        {
            const json &spawn = j.at("spawn");
            map.spawn = SpawnPoint{spawn.at("x").get<float>(), spawn.at("y").get<float>()};
        }

        const json &tiles = j.at("tiles");
        if (!tiles.is_array() || tiles.size() != static_cast<std::size_t>(map.width) * map.height)
            throw SchemaError(std::format("tile count {} does not match width * height = {}", tiles.size(),
                                          static_cast<std::size_t>(map.width) * map.height));
        map.tiles.reserve(tiles.size());
        for (const json &tile : tiles)
            map.tiles.push_back(tile.get<std::string>());

        if (j.contains("map_objects"))
            for (const json &entry : j.at("map_objects"))
                map.objects.push_back(PlacedObject{entry.at("type").get<std::string>(), readOrigin(entry),
                                                   readInteraction(entry)});

        if (j.contains("wild_pokemon"))
            for (const json &entry : j.at("wild_pokemon"))
            {
                PlacedCreature creature;
                creature.speciesId = entry.at("speciesId").get<int>();
                creature.levelMin = entry.value("level_min", entry.value("level", 5));
                creature.levelMax = entry.value("level_max", creature.levelMin);
                creature.origin = readOrigin(entry);
                if (entry.contains("allowedTiles"))
                    for (const json &t : entry.at("allowedTiles"))
                        creature.allowedTiles.push_back(MapTileCoord{t.at("x").get<int>(), t.at("y").get<int>()});
                creature.interaction = readInteraction(entry);
                map.creatures.push_back(std::move(creature));
            }

        if (j.contains("item_pickups"))
            for (const json &entry : j.at("item_pickups"))
                map.items.push_back(PlacedItem{entry.at("archetype").get<std::string>(),
                                               entry.at("itemId").get<std::string>(), entry.value("quantity", 1),
                                               readOrigin(entry), readInteraction(entry)});

        return map;
    }
}

namespace MapParser
{
    Result<MapDescription, AssetError> parseFile(const std::filesystem::path &path)
    {
        using R = Result<MapDescription, AssetError>;
        const std::string source = path.string();

        std::ifstream file(path);
        if (!file)
            return R::Err(AssetError{AssetErrorCode::FileNotFound, source, "cannot open map file"});

        json j;
        try
        {
            file >> j;
        }
        catch (const json::parse_error &e)
        {
            return R::Err(AssetError{AssetErrorCode::ParseFailure, source, e.what()});
        }

        try
        {
            return R::Ok(describe(j, source));
        }
        catch (const json::exception &e)
        {
            return R::Err(AssetError{AssetErrorCode::SchemaMismatch, source, e.what()});
        }
        catch (const SchemaError &e)
        {
            return R::Err(AssetError{AssetErrorCode::SchemaMismatch, source, e.what()});
        }
    }
}
