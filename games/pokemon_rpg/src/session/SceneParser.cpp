#include "pokemon_rpg/session/SceneParser.h"
#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <set>
#include <utility>
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/JsonReader.h"
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/Registry.h"
#include "pokemon_rpg/content/metadata/Tileset.h"
#include "pokemon_rpg/domain/battle/BattleArea.h"
#include "pokemon_rpg/ecs/GameComponents.h"
#include "pokemon_rpg/session/SessionSpatial.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::FloatRect;
using engine::JsonReader;
using engine::PrefabLibrary;
using engine::Registry;
using engine::Result;
using engine::Vec2f;
using engine::Vec2i;

namespace
{
    // In tiles. A rectangle drawn in Tiled comes divided by the tile size, so
    // rounding may leave an edge by a hair.
    constexpr float kSlack = 1e-3f;
    constexpr Vec2f kMinAreaSize{3.f, 2.f};

    struct Parser
    {
        const PrefabLibrary &prefabs;
        const AssetDatabase &assets;
        std::vector<std::string> &errors;
        Vec2i size{};       // in tiles
        bool sizeOk = false;
        std::set<std::string> entityIds{};

        // Whether nothing was reported since errors.size() was `before`.
        bool cleanSince(std::size_t before) const { return errors.size() == before; }

        float tileSize() const { return static_cast<float>(assets.tileSize()); }

        void readSize(JsonReader &in)
        {
            const std::size_t before = errors.size();
            size = in.vec2<int>("size");
            if (!cleanSince(before))
                return;
            sizeOk = size.x > 0 && size.y > 0;
            if (!sizeOk)
                in.error("size", "width and height must be > 0");
        }

        // The rows of "tiles" as one list. Reports rows that don't fit the size.
        std::vector<int> readCells(JsonReader &in)
        {
            std::vector<int> cells;
            const std::size_t before = errors.size();
            const auto rows = in.required<std::vector<std::vector<int>>>("tiles");
            if (!cleanSince(before) || !sizeOk)
                return cells;
            if (rows.size() != static_cast<std::size_t>(size.y))
                in.error("tiles", std::format("has {} rows, the size needs {}", rows.size(), size.y));
            for (std::size_t y = 0; y < rows.size(); ++y)
            {
                if (rows[y].size() != static_cast<std::size_t>(size.x))
                    in.error(std::format("tiles[{}]", y),
                             std::format("has {} tiles, the size needs {}", rows[y].size(), size.x));
                cells.insert(cells.end(), rows[y].begin(), rows[y].end());
            }
            return cells;
        }

        // Adds each layer that fits to `map`, which is created with the first
        // of them: only then is the size known to be a real one.
        void readLayer(JsonReader &in, std::optional<Map> &map)
        {
            TileLayer layer;
            layer.name = in.required<std::string>("name");
            const auto tilesetId = in.required<std::string>("tileset");
            const Tileset *tileset = in.ok() ? assets.find<Tileset>(tilesetId) : nullptr;
            if (in.ok() && !tileset)
                in.error("tileset", std::format("unknown {} '{}'", assets.sectionName<Tileset>(), tilesetId));

            const std::size_t before = errors.size();
            layer.cells = readCells(in);
            const bool cellsOk = cleanSince(before);
            in.finish();
            if (!tileset || !cellsOk || !sizeOk)
                return;

            layer.tileset = *tileset;
            if (!map)
                map.emplace(size.x, size.y, tileSize());
            const auto added = map->addLayer(std::move(layer));
            if (!added.ok())
                for (const std::string &error : added.error())
                    in.error("tiles", error);
        }

        std::map<std::string, SpawnPoint> readSpawns(JsonReader &in)
        {
            std::map<std::string, SpawnPoint> spawns;
            JsonReader reader = in.child("spawns");
            const auto read = [&](const std::string &name)
            {
                const std::size_t before = errors.size();
                const Vec2f at = reader.vec2(name);
                if (!cleanSince(before))
                    return;
                if (sizeOk && (at.x < 0.f || at.y < 0.f || at.x > static_cast<float>(size.x) ||
                               at.y > static_cast<float>(size.y)))
                    reader.error(name, "is outside the scene");
                spawns[name] = SpawnPoint{at.x * tileSize(), at.y * tileSize()};
            };
            read(Scene::kDefaultSpawn); // first, so a missing one is reported
            for (const std::string &name : reader.keys())
                if (name != Scene::kDefaultSpawn)
                    read(name);
            return spawns;
        }

        // Optional as a whole: a scene without "areas" has none.
        std::map<std::string, FloatRect> readAreas(JsonReader &in)
        {
            std::map<std::string, FloatRect> areas;
            if (!in.contains("areas"))
                return areas;
            JsonReader reader = in.child("areas");
            for (const std::string &name : reader.keys())
            {
                JsonReader area = reader.child(name);
                areas[name] = readArea(area);
            }
            return areas;
        }

        // In world px. Only a real rectangle if nothing was reported.
        FloatRect readArea(JsonReader &in)
        {
            if (!in.ok())
                return {}; // not an object, which is reported: no keys to read
            const std::size_t beforeAt = errors.size();
            const Vec2f at = in.vec2("at"); // top left corner
            const bool atOk = cleanSince(beforeAt);
            const std::size_t beforeExtent = errors.size();
            const Vec2f extent = in.vec2("size");
            const bool extentOk = cleanSince(beforeExtent);

            const Vec2f limit{static_cast<float>(size.x), static_cast<float>(size.y)};
            if (atOk && sizeOk && (at.x < -kSlack || at.y < -kSlack || at.x > limit.x + kSlack || at.y > limit.y + kSlack))
                in.error("at", "is outside the scene");
            if (extentOk && (extent.x < kMinAreaSize.x - kSlack || extent.y < kMinAreaSize.y - kSlack))
                in.error("size", std::format("must be at least {}x{} tiles", kMinAreaSize.x, kMinAreaSize.y));
            // Per axis: one that begins beyond the scene is reported at "at".
            const auto leaves = [](float start, float length, float end)
            { return start <= end + kSlack && start + length > end + kSlack; };
            if (atOk && extentOk && sizeOk && (leaves(at.x, extent.x, limit.x) || leaves(at.y, extent.y, limit.y)))
                in.error("size", "reaches out of the scene");
            in.finish();
            return FloatRect{at * tileSize(), extent * tileSize()};
        }

        void readId(JsonReader &in, Scene::Entity &entity)
        {
            if (!in.contains("id"))
                return;
            entity.id = in.required<std::string>("id");
            if (!in.ok())
                return;
            // "/" separates the scene's id from the entity's in a target key.
            if (entity.id.empty() || entity.id.find('/') != std::string::npos)
                in.error("id", "must not be empty or contain '/'");
            else if (!entityIds.insert(entity.id).second)
                in.error("id", std::format("'{}' is used twice in this scene", entity.id));
        }

        Scene::Entity readEntity(JsonReader &in)
        {
            Scene::Entity entity;
            readId(in, entity);
            entity.position = in.vec2("at") * tileSize();

            const std::size_t before = errors.size();
            const auto prefab = in.required<std::string>("prefab");
            const nlohmann::json noOverrides = nlohmann::json::object();
            const nlohmann::json *overrides = in.contains("components") ? in.object("components") : &noOverrides;
            const bool readable = cleanSince(before);
            in.finish();
            if (!readable)
                return entity;

            auto compiled = prefabs.compile(prefab, *overrides, in.path());
            if (!compiled.ok())
            {
                errors.insert(errors.end(), compiled.error().begin(), compiled.error().end());
                return entity;
            }
            entity.components = std::move(compiled).value();
            if (!in.contains("id") && entity.components.find<InteractableDef>())
                in.error("id", "required for an entity with an \"interactable\" component");
            return entity;
        }

        // What a "swarm" says about other entities of the scene, so its own
        // check can't see it (docs/12_swarm, D118). Only for a scene without
        // errors: an entity that didn't compile would look like a wrong member.
        void checkSwarms(const std::vector<Scene::Entity> &entities)
        {
            std::set<std::string> taken; // ids in a swarm
            for (std::size_t i = 0; i < entities.size(); ++i)
            {
                const SwarmDef *swarm = entities[i].components.find<SwarmDef>();
                if (!swarm)
                    continue;
                const std::string at = std::format("entities[{}].components.swarm", i);

                const auto checkMember = [&](const std::string &key, const std::string &id)
                {
                    const auto named = std::ranges::find(entities, id, &Scene::Entity::id);
                    if (id.empty() || named == entities.end())
                        errors.push_back(std::format("{}.{}: no entity '{}' in this scene", at, key, id));
                    else if (const auto *wander = named->components.find<WanderDef>(); !wander)
                        errors.push_back(std::format("{}.{}: '{}' needs \"wander\" to be in a swarm", at, key, id));
                    else if (!wander->allowedTiles.empty())
                        errors.push_back(std::format("{}.{}: '{}' can't have \"wander.allowedTiles\": the swarm's "
                                                     "territory replaces them", at, key, id));
                    else if (swarm->battle && !named->components.find<CreatureDef>())
                        errors.push_back(std::format("{}.{}: '{}' needs \"creature\" to be in a swarm with a "
                                                     "\"battle\"", at, key, id));
                    else if (!taken.insert(id).second)
                        errors.push_back(std::format("{}.{}: '{}' is in a swarm already", at, key, id));
                };
                if (swarm->leader)
                    checkMember("leader", *swarm->leader);
                for (std::size_t m = 0; m < swarm->members.size(); ++m)
                    checkMember(std::format("members[{}]", m), swarm->members[m]);

                const Vec2f centre = entities[i].position * (1.f / tileSize());
                if (centre.x - swarm->roam.x < -kSlack || centre.y - swarm->roam.y < -kSlack ||
                    centre.x + swarm->roam.x > static_cast<float>(size.x) + kSlack ||
                    centre.y + swarm->roam.y > static_cast<float>(size.y) + kSlack)
                    errors.push_back(at + ".roam: the territory leaves the scene");
            }
        }

        // What a "team" says about its scene (docs/14_trainer_battle, D145):
        // its field is one of the areas, and the leader stands beside it. Like
        // checkSwarms, only for a scene without errors.
        void checkTeams(const std::vector<Scene::Entity> &entities, const std::map<std::string, FloatRect> &areas)
        {
            for (std::size_t i = 0; i < entities.size(); ++i)
            {
                const TeamDef *team = entities[i].components.find<TeamDef>();
                if (!team)
                    continue;
                const std::string at = std::format("entities[{}].components.team.field", i);
                const auto area = areas.find(team->field);
                if (area == areas.end())
                {
                    errors.push_back(std::format("{}: no area '{}' in this scene", at, team->field));
                    continue;
                }
                // Spawned aside, so its box is the one it will have in the game.
                Registry aside;
                const auto leader = prefabs.spawn(aside, entities[i].components, entities[i].position);
                const auto box = SessionSpatial::boxOf(aside, leader, tileSize());
                if (box && BattleArea::rectangle(area->second).overlapsBox(*box))
                    errors.push_back(
                        std::format("{}: the leader stands in '{}', it must stand beside it", at, team->field));
            }
        }
    };
}

Result<Scene, std::vector<std::string>> SceneParser::parse(const nlohmann::json &document, const std::string &id,
                                                           const PrefabLibrary &prefabs, const AssetDatabase &assets)
{
    using ParseResult = Result<Scene, std::vector<std::string>>;

    std::vector<std::string> errors;
    Parser parser{prefabs, assets, errors};
    JsonReader in(document, "", errors);
    if (!in.ok())
        return ParseResult::Err(std::move(errors)); // not an object: there is nothing to read
    const auto name = in.required<std::string>("name");
    parser.readSize(in);

    std::optional<Map> map;
    bool anyLayer = false;
    const std::size_t beforeLayers = errors.size();
    in.forEachObject("layers",
                     [&](JsonReader &layer)
                     {
                         anyLayer = true;
                         parser.readLayer(layer, map);
                     });
    if (!anyLayer && in.contains("layers") && parser.cleanSince(beforeLayers))
        in.error("layers", "needs at least one layer");

    auto spawns = parser.readSpawns(in);
    auto areas = parser.readAreas(in);
    std::vector<Scene::Entity> entities;
    in.forEachObject("entities", [&](JsonReader &entity) { entities.push_back(parser.readEntity(entity)); });
    in.finish();
    if (errors.empty())
    {
        parser.checkSwarms(entities);
        parser.checkTeams(entities, areas);
    }

    if (!errors.empty())
        return ParseResult::Err(std::move(errors));
    return ParseResult::Ok(
        Scene{id, name, std::move(*map), std::move(spawns), std::move(areas), std::move(entities)});
}

} // namespace pokemon_rpg
