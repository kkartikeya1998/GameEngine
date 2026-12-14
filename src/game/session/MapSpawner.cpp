#include "game/session/MapSpawner.h"

#include <cstddef>
#include <format>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/metadata/CollisionAssetMetadata.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/logging/Logger.h"
#include "engine/utility/Assert.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/core/Random.h"
#include "game/ecs/factories/WildPokemonFactory.h"
#include "game/ecs/interaction/InteractableComponent.h"
#include "game/ecs/interaction/WorldItemComponent.h"

namespace
{
    // Gives `id` the placed entry's interaction, replacing the archetype's.
    void applyInteraction(Registry &registry, EntityID id, const std::optional<std::string> &interaction,
                          const AssetDatabase &assets, const std::string &source)
    {
        if (!interaction)
            return;
        if (!assets.find<InteractionAssetMetadata>(*interaction))
        {
            LOG_ERROR(std::format("MapSpawner: unknown interaction '{}' in {} — entity keeps its archetype's",
                                  *interaction, source));
            return;
        }
        registry.add<InteractableComponent>(id, *interaction);
    }

    // Names the placement of `id`, if it is interactable (from its archetype or
    // its entry), so a one-shot interaction stays completed when the map is
    // loaded again (D31).
    void setTargetKey(Registry &registry, EntityID id, const MapDescription &desc, std::string_view list,
                      std::size_t index)
    {
        if (auto *interactable = registry.get<InteractableComponent>(id))
            interactable->targetKey = std::format("{}/{}/{}", desc.id, list, index);
    }

    // Creates an entity from `archetype`, or logs and returns nullopt.
    std::optional<EntityID> populate(Registry &registry, const EntityFactory &entities, const std::string &archetype,
                                     MapPosition origin, const std::string &what, const std::string &source)
    {
        EntityID id = registry.create();
        Result<void, AssetError> result =
            entities.populate(registry, id, archetype, origin.x, origin.y, RenderLayer::Characters);
        if (!result)
        {
            LOG_ERROR(std::format("MapSpawner: skipping {} in {} — {}", what, source, result.error().toString()));
            registry.destroy(id);
            return std::nullopt;
        }
        return id;
    }

    // Adds the Render entry `typeName` to `tileset` and returns its number, or
    // logs and returns kEmpty.
    int addTile(Tileset &tileset, const std::string &typeName, const AssetDatabase &assets, const std::string &source)
    {
        // A visibly blank tile is easier to find and fix in content than a failed load.
        const RenderAssetMetadata *meta = assets.findRender(typeName);
        if (!meta)
        {
            LOG_ERROR(std::format("MapSpawner: unknown tile render id '{}' in {} — leaving its tiles blank", typeName,
                                  source));
            return TileLayer::kEmpty;
        }

        const auto &render = meta->RenderData; // the member hides the type name here
        if (tileset.tiles.empty())
        {
            tileset.imagePath = render.texturePath;
            tileset.scale = render.renderScale;
        }
        else if (tileset.imagePath != render.texturePath || tileset.scale != render.renderScale)
        {
            LOG_ERROR(std::format("MapSpawner: tile '{}' in {} has another texture or scale than the map's first tile — "
                                  "leaving its tiles blank",
                                  typeName, source));
            return TileLayer::kEmpty;
        }

        const CollisionAssetMetadata *collision = assets.findCollision(typeName);
        const bool solid = collision && collision->data.solid;
        tileset.tiles.push_back(Tileset::Tile{render.textureRect, solid ? TerrainType::Wall : TerrainType::Ground});
        return static_cast<int>(tileset.tiles.size()) - 1;
    }
}

namespace MapSpawner
{
    Map buildMap(const MapDescription &desc, const AssetDatabase &assets, float tileSize)
    {
        // Old maps name a Render entry per tile. The names this map uses become
        // one tileset, numbered as they first appear.
        TileLayer layer;
        layer.name = "ground";
        std::unordered_map<std::string_view, int> numbers;

        for (std::size_t i = 0; i < desc.tiles.size(); ++i)
        {
            const std::string &typeName = desc.tiles[i];
            const auto [entry, isNew] = numbers.try_emplace(typeName, TileLayer::kEmpty);
            if (isNew)
                entry->second = addTile(layer.tileset, typeName, assets, desc.source);
            layer.cells.push_back(entry->second);
        }

        Map map(desc.width, desc.height, tileSize);
        const auto added = map.addLayer(std::move(layer));
        ENGINE_ASSERT_MSG(added.ok(), "MapSpawner: the parser checked the tile count and the numbers are its own");
        return map;
    }

    void spawnEntities(const MapDescription &desc, Registry &registry, const AssetDatabase &assets,
                       const EntityFactory &entities, float wildCreatureSpeed, Random &random)
    {
        for (std::size_t i = 0; i < desc.objects.size(); ++i)
        {
            const PlacedObject &object = desc.objects[i];
            if (auto id = populate(registry, entities, object.archetype, object.origin, "map_object", desc.source))
            {
                applyInteraction(registry, *id, object.interaction, assets, desc.source);
                setTargetKey(registry, *id, desc, "map_objects", i);
            }
        }

        for (std::size_t i = 0; i < desc.creatures.size(); ++i)
        {
            const PlacedCreature &creature = desc.creatures[i];
            const int level = random.range(creature.levelMin, creature.levelMax); // levelMin when levelMax <= levelMin

            std::unordered_set<TileCoord, TileCoordHash> allowedTiles;
            for (MapTileCoord t : creature.allowedTiles)
                allowedTiles.insert(TileCoord{t.x, t.y});

            // makeWildPokemon spawns even for an unknown species (populate logs it), so
            // there is no skip here.
            const EntityID id = makeWildPokemon(registry, creature.speciesId, level, creature.origin.x,
                                                creature.origin.y, entities, wildCreatureSpeed,
                                                std::move(allowedTiles));
            applyInteraction(registry, id, creature.interaction, assets, desc.source);
            setTargetKey(registry, id, desc, "wild_pokemon", i);
        }

        for (std::size_t i = 0; i < desc.items.size(); ++i)
        {
            const PlacedItem &item = desc.items[i];
            const std::string what = std::format("item_pickup '{}'", item.itemId);
            if (auto id = populate(registry, entities, item.archetype, item.origin, what, desc.source))
            {
                registry.add<WorldItemComponent>(*id, item.itemId, item.quantity);
                applyInteraction(registry, *id, item.interaction, assets, desc.source);
                setTargetKey(registry, *id, desc, "item_pickups", i);
            }
        }
    }
}
