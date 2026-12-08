#include "game/session/MapSpawner.h"

#include <cstddef>
#include <format>
#include <string_view>
#include <unordered_set>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/metadata/CollisionAssetMetadata.h"
#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/logging/Logger.h"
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
}

namespace MapSpawner
{
    Map buildMap(const MapDescription &desc, const AssetDatabase &assets, float tileSize)
    {
        Map map(desc.width, desc.height, tileSize);

        for (int y = 0; y < desc.height; y++)
        {
            for (int x = 0; x < desc.width; x++)
            {
                const std::string &typeName = desc.tiles[static_cast<std::size_t>(y * desc.width + x)];

                const RenderAssetMetadata *tileMeta = assets.findRender(typeName);
                if (!tileMeta)
                {
                    // A visibly blank tile is easier to find and fix in content than a failed load.
                    LOG_ERROR(std::format("MapSpawner: unknown tile render id '{}' at ({},{}) in {} — leaving tile blank",
                                          typeName, x, y, desc.source));
                    continue;
                }

                Tile tile;
                // Traversal modes (Water/Surfing) are game rules, not engine collision data. Tiles keep
                // Tile's default (Walking) until the game registers its own tile-traversal metadata.
                const CollisionAssetMetadata *tileCollision = assets.findCollision(typeName);
                if (tileCollision && tileCollision->data.solid)
                    tile.setTerrain(TerrainType::Wall);

                tile.setSpriteAsset(SpriteAssetComponent(typeName, RenderLayer::Terrain, tileMeta->RenderData.renderScale));
                tile.setSpriteFrame(SpriteFrameComponent(typeName, tileMeta->RenderData.texturePath,
                                                         tileMeta->RenderData.textureRect,
                                                         tileMeta->RenderData.sourceTileSize));
                map.set_tile(x, y, tile);
            }
        }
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
