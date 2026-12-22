// The content the game ships, assets/ itself: all of it must load, as it does
// when the game starts, and a few facts about it must hold. A change to the
// content that breaks one of these on purpose updates the test.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <numeric>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/AssetFiles.h"
#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/assets/metadata/Sheet.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/physics/Boxes.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/resources/ResourceCache.h"
#include "engine/core/EngineConfig.h"
#include "engine/ecs/ComponentRegistry.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/math/AABB.h"
#include "engine/math/Rect.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/content/ContentManifestLoader.h"
#include "pokemon_rpg/content/GameAssets.h"
#include "pokemon_rpg/content/metadata/InteractionAssetMetadata.h"
#include "pokemon_rpg/content/metadata/InteractionSteps.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/AIMoves.h"
#include "pokemon_rpg/domain/battle/BattleVenue.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/GameComponents.h"
#include "pokemon_rpg/ecs/graphics/SpriteDepth.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/interaction/TriggerContact.h"
#include "pokemon_rpg/ecs/interaction/WarpComponent.h"
#include "pokemon_rpg/ui/TextWrap.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"
#include "pokemon_rpg/ecs/inventory/InventoryComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/FreeSpot.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/ecs/movement/MovementSystem.h"
#include "pokemon_rpg/ecs/movement/VerticalMotion.h"
#include "pokemon_rpg/ecs/npc/NpcComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmSystem.h"
#include "pokemon_rpg/ecs/npc/TileRestrictionComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/MoveMotions.h"
#include "pokemon_rpg/content/metadata/ItemMetadata.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"
#include "pokemon_rpg/ecs/battle/BattleAISystem.h"
#include "pokemon_rpg/ecs/battle/BurstSystem.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/ecs/animation/FloatingTextSystem.h"
#include "pokemon_rpg/ecs/battle/HealthBarAnchorComponent.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/player/PlayerControlComponent.h"
#include "pokemon_rpg/session/Scene.h"
#include "pokemon_rpg/session/SceneSpawner.h"
#include "pokemon_rpg/session/SessionContent.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/ecs/graphics/HeadHeight.h"
#include "pokemon_rpg/state/HealthBarRenderer.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"
#include "pokemon_rpg/state/SpeciesPicture.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::AnimationComponent;
using engine::AnimationSet;
using engine::AnimationSystem;
using engine::AssetDatabase;
using engine::CollisionComponent;
using engine::Color;
using engine::ComponentRegistry;
using engine::DirectionComponent;
using engine::EngineConfig;
using engine::EntityID;
using engine::FileSystemAssetResolver;
using engine::FloatRect;
using engine::FontHandle;
using engine::IntRect;
using engine::JsonMetadataSource;
using engine::PositionComponent;
using engine::Random;
using engine::SpatialIndex;
using engine::registerEngineComponents;
using engine::Registry;
using engine::ResourceCache;
using engine::Sheet;
using engine::SpriteAssetComponent;
using engine::Vec2f;
using engine::VelocityComponent;
namespace Boxes = engine::Boxes;

namespace
{
    constexpr Vec2f kPosition{250.f, 280.f};

    // Loads assets/ like PokemonGame does. Throws AssetLoadException, which
    // lists every problem, if any file is broken.
    struct Fixture
    {
        Fixture()
            : manifest(ContentManifestLoader::load(FileSystemAssetResolver(GAME_ASSETS_DIR))), assets(config()),
              content(load())
        {
        }

        static EngineConfig config()
        {
            EngineConfig config;
            config.tileSize = static_cast<int>(GameConfig{}.tileSize);
            config.assetRoot = GAME_ASSETS_DIR;
            return config;
        }

        SessionContent load()
        {
            GameAssets::registerAndLoad(assets, GAME_ASSETS_DIR);
            assets.finalize();
            registerEngineComponents(components);
            registerGameComponents(components, random, manifest.movement);
            return SessionContent::load(GAME_ASSETS_DIR, manifest, JsonMetadataSource{}, components, assets);
        }

        std::vector<std::string> sceneIds() const
        {
            std::vector<std::string> ids;
            content.scenes.forEach([&](const Scene &scene) { ids.push_back(scene.id); });
            return ids;
        }

        const Scene &scene(const std::string &id) const
        {
            const Scene *scene = content.scenes.find(id);
            REQUIRE(scene != nullptr);
            return *scene;
        }

        EntityID spawn(const std::string &prefab)
        {
            const auto entity = content.prefabs.spawn(registry, prefab, kPosition);
            REQUIRE(entity.ok());
            return entity.value();
        }

        // Like a scene's entity with these "components".
        EntityID place(const std::string &prefab, const char *overrides)
        {
            const auto defs = content.prefabs.compile(prefab, nlohmann::json::parse(overrides), "entities[0]");
            const std::string first = defs.ok() ? "" : defs.error().front();
            REQUIRE_MESSAGE(defs.ok(), first);
            return content.prefabs.spawn(registry, defs.value(), kPosition);
        }

        void checkCollider(EntityID entity, const CollisionComponent &expected)
        {
            const auto *box = registry.get<CollisionComponent>(entity);
            REQUIRE(box != nullptr);
            CHECK(box->offsetX == expected.offsetX);
            CHECK(box->offsetY == expected.offsetY);
            CHECK(box->width == expected.width);
            CHECK(box->height == expected.height);
            CHECK(box->solid == expected.solid);
        }

        float depth(EntityID entity)
        {
            return spriteDepth(*registry.get<SpriteAssetComponent>(entity), *registry.get<PositionComponent>(entity));
        }

        ContentManifest manifest;
        AssetDatabase assets;
        Random random{1};
        ComponentRegistry components;
        SessionContent content; // after the members load() fills and it refers to
        Registry registry;
    };

    // Where a solid box's top is (world px above its entity's elevation), or nothing for a box without one.
    std::optional<float> topOf(const Registry &registry, EntityID id)
    {
        const auto *box = registry.get<CollisionComponent>(id);
        if (!box || !box->solid || !std::isfinite(box->sizeZ))
            return std::nullopt;
        return box->offsetZ + box->sizeZ;
    }

    // The box of a Pokemon, as its form has it.
    CollisionComponent boxOfForm(const Fixture &f, const std::string &species)
    {
        Registry registry;
        const auto form = f.content.prefabs.spawn(registry, "forms/" + species, Vec2f{0.f, 0.f});
        REQUIRE(form.ok());
        return *registry.get<CollisionComponent>(form.value());
    }

    // The widest Pokemon there is: whoever the player may become fits where it does.
    std::string widestSpecies(const Fixture &f)
    {
        std::string widest;
        float width = 0.f;
        for (const engine::AssetFile &file :
             engine::findAssetFiles(std::filesystem::path(GAME_ASSETS_DIR) / "prefabs" / "forms", ".prefab.json"))
            if (const float its = boxOfForm(f, file.id).width; its > width)
            {
                widest = file.id;
                width = its;
            }
        REQUIRE_FALSE(widest.empty());
        return widest;
    }

    // A scene as the player finds it on foot: its map, and the boxes of what stands still and blocks. The player has
    // its own box, or that of the Pokemon `as`.
    struct Standing
    {
        Standing(const Fixture &f, const std::string &sceneId, const std::string &as = "") : scene(f.scene(sceneId))
        {
            if (as.empty())
            {
                Registry players;
                const auto player = f.content.prefabs.spawn(players, f.content.player, Vec2f{0.f, 0.f});
                box = *players.get<CollisionComponent>(player);
            }
            else
                box = boxOfForm(f, as);
            SceneSpawner::spawnEntities(scene, world, f.content.prefabs);
            for (const EntityID id : world.collect<CollisionComponent>())
                if (world.get<CollisionComponent>(id)->solid && !world.has<WanderAIComponent>(id))
                    solids.push_back(*Boxes::boxOf(world, id));
        }

        AABB playerAt(float x, float y) const { return box.resolve(x, y); }

        bool isFree(const AABB &at) const
        {
            return scene.map.inBounds(at) && scene.map.isWalkable(at) &&
                   std::ranges::none_of(solids, [&](const AABB &solid) { return solid.intersects(at); });
        }

        // Which of the boxes the player touches on its way everywhere it can walk to from the default spawn, in steps
        // of 1/8 tile and without jumping.
        std::vector<bool> reached(const std::vector<AABB> &goals) const
        {
            const float step = GameConfig{}.tileSize / 8.f;
            const int columns = static_cast<int>(scene.map.getWidth() * scene.map.getTileSize() / step) + 1;
            // The box has to stay on the map, not the position, which is below the feet: a large one's is past the edge
            // when it stands at the bottom.
            const float lowest = scene.map.getHeight() * scene.map.getTileSize() - box.offsetY;
            const int rows = static_cast<int>(lowest / step) + 1;
            std::vector<bool> seen(static_cast<std::size_t>(columns * rows));
            std::vector<bool> touched(goals.size());
            std::vector<std::pair<int, int>> open;
            const auto visit = [&](int x, int y)
            {
                if (x < 0 || y < 0 || x >= columns || y >= rows || seen[static_cast<std::size_t>(y * columns + x)])
                    return;
                const AABB at = playerAt(static_cast<float>(x) * step, static_cast<float>(y) * step);
                if (!isFree(at))
                    return;
                seen[static_cast<std::size_t>(y * columns + x)] = true;
                for (std::size_t i = 0; i < goals.size(); ++i)
                    if (goals[i].intersects(at))
                        touched[i] = true;
                open.emplace_back(x, y);
            };
            const SpawnPoint start = scene.spawns.at(Scene::kDefaultSpawn);
            visit(static_cast<int>(std::lround(start.x / step)), static_cast<int>(std::lround(start.y / step)));
            while (!open.empty())
            {
                const auto [x, y] = open.back();
                open.pop_back();
                visit(x + 1, y);
                visit(x - 1, y);
                visit(x, y + 1);
                visit(x, y - 1);
            }
            return touched;
        }

        const Scene &scene; // the fixture's content, which outlives the test's use of it
        CollisionComponent box;
        Registry world;
        std::vector<AABB> solids;
    };

    // The shipped player walks north into the solid box of `obstacle` (centred on it, from a tile below), on an
    // open map, and once it is stuck against it jumps if `jump`, still walking. True if after 2 s it is past the
    // box (its own box wholly north of it) and back on the ground.
    bool crosses(const Fixture &f, const std::string &obstacle, bool jump)
    {
        const float tile = GameConfig{}.tileSize;
        const Map map{12, 12, tile};
        Registry registry;
        SpatialIndex index;
        const SessionNavigation navigation{map, registry, index};

        const auto prop = f.content.prefabs.spawn(registry, obstacle, Vec2f{6.f * tile, 6.f * tile});
        REQUIRE(prop.ok());
        const auto *propPosition = registry.get<PositionComponent>(prop.value());
        const AABB box = registry.get<CollisionComponent>(prop.value())->resolve(propPosition->x, propPosition->y);
        const auto player = f.content.prefabs.spawn(registry, "characters/player",
                                                    Vec2f{box.x + box.width / 2.f, box.y + box.height + tile});
        REQUIRE(player.ok());
        REQUIRE(registry.has<ElevationComponent>(player.value()));
        SessionSpatial::rebuild(index, registry, map);

        const VerticalMotion::Jump arc = VerticalMotion::jumpOf(f.manifest.jump, tile);
        bool jumped = false;
        for (int step = 0; step < 120; ++step)
        {
            const float before = registry.get<PositionComponent>(player.value())->y;
            auto &intent = *registry.get<ActorIntentComponent>(player.value()); // the prefab's "movement" adds it
            intent.move = {0.f, -1.f};
            MovementSystem::update(registry, player.value(), navigation, arc, VerticalMotion::Hover{}, 1.f / 60.f);
            const bool stuck = registry.get<PositionComponent>(player.value())->y == before;
            if (jump && stuck && !jumped)
            {
                intent.jump = true;
                MovementSystem::update(registry, player.value(), navigation, arc, VerticalMotion::Hover{}, 1.f / 60.f);
                intent.clearPresses();
                jumped = true;
            }
        }
        const auto *position = registry.get<PositionComponent>(player.value());
        const AABB playerBox = registry.get<CollisionComponent>(player.value())->resolve(position->x, position->y);
        CHECK(jumped == jump); // it did reach the box
        return playerBox.y + playerBox.height <= box.y && registry.get<ElevationComponent>(player.value())->grounded();
    }
}

TEST_SUITE("ShippedContent")
{
    TEST_CASE("everything in assets/ loads, every scene spawns all its entities, and the first two are as they were")
    {
        const Fixture f;
        CHECK(f.manifest.startScene == "route_1");
        for (const std::string &id : f.sceneIds())
        {
            CAPTURE(id);
            Registry world;
            SceneSpawner::spawnEntities(f.scene(id), world, f.content.prefabs);
            CHECK(world.collect<PositionComponent>().size() == f.scene(id).entities.size());
        }

        const std::vector<std::pair<std::string, std::size_t>> entityCounts{{"route_1", 40}, {"viridian_forest", 15}};
        for (const auto &[id, count] : entityCounts)
        {
            CAPTURE(id);
            Registry world;
            SceneSpawner::spawnEntities(f.scene(id), world, f.content.prefabs);
            CHECK(world.collect<PositionComponent>().size() == count);
            const SpawnPoint spawn = f.scene(id).spawns.at(Scene::kDefaultSpawn);
            CHECK(spawn.x == 200.f);
            CHECK(spawn.y == 800.f);
        }
    }

    TEST_CASE("the banner and the Bulbasaur of route_1 have keys of their own for the gift")
    {
        const Fixture f;
        Registry world;
        SceneSpawner::spawnEntities(f.scene("route_1"), world, f.content.prefabs);
        std::vector<std::string> keys;
        world.each<InteractableComponent>([&](EntityID, const InteractableComponent &interactable)
        {
            for (const InteractableComponent::Option &option : interactable.options)
                if (option.interactionId == "route1/wild_gift")
                    keys.push_back(interactable.targetKey);
        });
        std::ranges::sort(keys);
        CHECK(keys == std::vector<std::string>{"route_1/blue_banner_1", "route_1/bulbasaur_1"});
    }

    TEST_CASE("the Bulbasaur of route_1 offers Battle, then Talk, under its name, both on a press")
    {
        const Fixture f;
        Registry world;
        SceneSpawner::spawnEntities(f.scene("route_1"), world, f.content.prefabs);
        int found = 0;
        world.each<InteractableComponent>([&](EntityID, const InteractableComponent &interactable)
        {
            if (interactable.targetKey != "route_1/bulbasaur_1")
                return;
            ++found;
            CHECK(interactable.name == "Bulbasaur");
            REQUIRE(interactable.options.size() == 2);
            CHECK(interactable.options[0].label == "Battle");
            CHECK(interactable.options[0].interactionId == "wild_battle");
            CHECK(interactable.options[1].label == "Talk");
            CHECK(interactable.options[1].interactionId == "route1/wild_gift");
            for (const InteractableComponent::Option &option : interactable.options)
                CHECK(option.trigger == InteractableComponent::Trigger::Press);
        });
        CHECK(found == 1);
    }

    TEST_CASE("the Charmander of viridian_forest ambushes a player who comes within 1.5 tiles")
    {
        const Fixture f;
        Registry world;
        SceneSpawner::spawnEntities(f.scene("viridian_forest"), world, f.content.prefabs);
        int found = 0;
        world.each<InteractableComponent>([&](EntityID id, const InteractableComponent &interactable)
        {
            if (interactable.targetKey != "viridian_forest/charmander_1")
                return;
            ++found;
            REQUIRE(interactable.options.size() == 1);
            CHECK(interactable.options[0].interactionId == "wild_ambush");
            CHECK(interactable.options[0].trigger == InteractableComponent::Trigger::Proximity);
            CHECK(interactable.options[0].radius == doctest::Approx(1.5f * GameConfig{}.tileSize));
            CHECK(world.has<CreatureComponent>(id));
            CHECK(world.has<WildComponent>(id));
            CHECK(world.has<CollisionComponent>(id));
        });
        CHECK(found == 1);
    }

    TEST_CASE("wild_battle and wild_ambush are repeatable battles with a line for each outcome, the ambush after a 1 s alert")
    {
        const Fixture f;
        auto checkBattle = [](const InteractionStep &step)
        {
            CHECK(step.type == "battle");
            const auto *battle = dynamic_cast<const BattleStep *>(&step);
            REQUIRE(battle != nullptr);
            for (const StepList *list : {&battle->won, &battle->lost, &battle->fled})
            {
                REQUIRE(list->size() == 1);
                CHECK((*list)[0]->type == "dialogue");
            }
            REQUIRE(battle->caught.size() == 1); // the owner's words (D229)
            const auto *line = dynamic_cast<const DialogueStep *>(battle->caught[0].get());
            REQUIRE(line != nullptr);
            CHECK(line->text == "Gotcha! {caught} has joined your team.");
        };

        const auto *battle = f.assets.find<InteractionAssetMetadata>("wild_battle");
        REQUIRE(battle != nullptr);
        CHECK(battle->repeatable); // fled or lost: the player may try again
        REQUIRE(battle->steps.size() == 1);
        checkBattle(*battle->steps[0]);

        const auto *ambush = f.assets.find<InteractionAssetMetadata>("wild_ambush");
        REQUIRE(ambush != nullptr);
        CHECK(ambush->repeatable);
        REQUIRE(ambush->steps.size() == 2);
        CHECK(ambush->steps[0]->type == "alert"); // no dialogue: gameplay goes on while the "!" shows
        const auto *alert = dynamic_cast<const AlertStep *>(ambush->steps[0].get());
        REQUIRE(alert != nullptr);
        CHECK(alert->seconds == 1.f);
        checkBattle(*ambush->steps[1]);
    }

    // D135: the flock's own lines; otherwise the steps of wild_ambush and wild_battle.
    TEST_CASE("swarm_battle and swarm_ambush are repeatable battles with the flock's lines, the ambush after a 1 s alert")
    {
        const Fixture f;
        const auto lineOf = [](const StepList &list)
        {
            REQUIRE(list.size() == 1);
            const auto *dialogue = dynamic_cast<const DialogueStep *>(list[0].get());
            REQUIRE(dialogue != nullptr);
            return dialogue->text;
        };
        for (const std::string id : {"swarm_battle", "swarm_ambush"})
        {
            CAPTURE(id);
            const auto *script = f.assets.find<InteractionAssetMetadata>(id);
            REQUIRE(script != nullptr);
            CHECK(script->repeatable); // any survivor can start it again
            const bool ambush = id == "swarm_ambush";
            REQUIRE(script->steps.size() == (ambush ? 2u : 1u));
            if (ambush)
            {
                const auto *alert = dynamic_cast<const AlertStep *>(script->steps[0].get());
                REQUIRE(alert != nullptr);
                CHECK(alert->seconds == 1.f);
            }
            const auto *battle = dynamic_cast<const BattleStep *>(script->steps.back().get());
            REQUIRE(battle != nullptr);
            CHECK(lineOf(battle->won) == "The flock is beaten!");
            CHECK(lineOf(battle->lost) == "You ran back to safety...");
            CHECK(lineOf(battle->fled) == "You got away from the flock!");
            CHECK(lineOf(battle->caught) == "Gotcha! {caught} has joined your team.");
        }
    }

    // D168: a move whose reach the AI doesn't know is never used by an opponent.
    TEST_CASE("opponents can use every move, and their bodies don't keep a burst around them from reaching")
    {
        Fixture f;
        const float tile = GameConfig{}.tileSize;
        std::size_t around = 0;
        f.assets.repository<Species>().forEach([&](const std::string &id, const Species &species)
        {
            CAPTURE(id);
            const auto *box = f.registry.get<CollisionComponent>(f.spawn("pokemon/" + id));
            REQUIRE(box != nullptr);
            for (const std::string &name : species.moves)
            {
                CAPTURE(name);
                const std::optional<AIMove> move = AIMoves::of(*f.assets.find<MoveMetadata>(name)->motion, 0, tile);
                REQUIRE(move.has_value());
                // What flies or goes off somewhere else starts in the middle of its user's body, and must get out of it.
                if (move->kind == AIMove::Kind::Projectile || move->kind == AIMove::Kind::Wave ||
                    move->kind == AIMove::Kind::BurstAt)
                    CHECK(std::hypot(box->width, box->height) / 2.f < move->range * BattleAISystem::REACH_FRACTION);
                if (move->kind != AIMove::Kind::BurstAround)
                    continue;
                ++around;
                // Walking up it stops where the two boxes touch, half of its own from its middle.
                CHECK(box->width / 2.f < move->radii.x * BattleAISystem::REACH_FRACTION);
                CHECK(box->height / 2.f < move->radii.y * BattleAISystem::REACH_FRACTION);
            }
        });
        CHECK(around == 22); // 7 know Lava Plume, 15 know Bulldoze, Camerupt both
    }

    // D171: one hit of it takes most or all of the HP of a new player.
    TEST_CASE("no opponent of the two scenes knows Seed Bomb, and of those with several moves only the Politoed aims ahead")
    {
        Fixture f;
        const auto seedBomb = f.assets.handle<MoveMetadata>("seed_bomb");
        int bulbasaurs = 0;
        for (const char *id : {"route_1", "viridian_forest"})
        {
            CAPTURE(id);
            Registry world;
            SceneSpawner::spawnEntities(f.scene(id), world, f.content.prefabs);
            for (const EntityID entity : world.collect<CreatureComponent>())
            {
                const MovesetComponent &moves = *world.get<MovesetComponent>(entity);
                CHECK(std::ranges::count(moves.slots, seedBomb) == 0);
                const CreatureComponent &creature = *world.get<CreatureComponent>(entity);
                bulbasaurs += creature.species == f.assets.handle<Species>("bulbasaur");
                if (moves.count > 1)
                    CHECK((creature.level >= f.manifest.battle.aimAheadLevel) == world.has<TeamComponent>(entity));
            }
        }
        CHECK(bulbasaurs == 2);
        for (const auto &member : f.content.teams.at("viridian_forest/politoed_1"))
        {
            const auto *creature = member.find<CreatureDef>();
            REQUIRE(creature != nullptr);
            CHECK(creature->level.max < f.manifest.battle.aimAheadLevel);
            if (creature->species == "bulbasaur")
                CHECK(creature->moves == std::vector<std::string>{"tackle", "acid"});
        }
        CHECK(f.assets.find<Species>("politoed")->moves ==
              std::vector<std::string>{"tackle", "water_gun", "whirlpool"});
    }

    // D129, D137: in a group, whose members know only dashes, who circles has to fly in before it can attack, and who waits to join stays near enough to see.
    TEST_CASE("battle: the circle is out of every dash's reach, the reserves' circle farther out and inside the view")
    {
        Fixture f;
        const BattleTuning &battle = f.manifest.battle;
        const GameConfig game;
        CHECK(battle.attackers == 1);

        float longest = 0.f; // tiles
        f.assets.repository<MoveMetadata>().forEach([&](const std::string &, const MoveMetadata &move)
        {
            if (const auto *dash = dynamic_cast<const DashMotion *>(move.motion.get()))
                longest = std::max(longest, dash->range);
        });
        REQUIRE(longest > 0.f);

        // The circle is the room between two bodies (D209), so alone it must be longer than a dash. The two largest must
        // still have it all inside the reserves' circle, which is where BattleAISystem stops them.
        float halfDiagonal = 0.f; // world px, of the largest form
        for (const auto &[id, components] : f.content.forms)
        {
            const auto *box = f.registry.get<CollisionComponent>(f.spawn("forms/" + id));
            REQUIRE(box != nullptr);
            halfDiagonal = std::max(halfDiagonal, std::hypot(box->width, box->height) / 2.f);
        }
        CHECK(battle.circle > longest);
        CHECK((battle.circle * game.tileSize) + (2.f * halfDiagonal) < battle.reserveCircle * game.tileSize);

        CHECK(battle.reserveCircle > battle.circle);
        CHECK(battle.reserveCircle * game.tileSize < game.cameraViewHeight() / 2.f);
        // The battle's area goes round that circle, and all of it is in view too (D139).
        CHECK((battle.reserveCircle + battle.areaMargin) * game.tileSize < game.cameraViewHeight() / 2.f);
    }

    TEST_CASE("a faint is over before the next of a team is sent out, and every Pokemon's hurt clip before it blinks (D176)")
    {
        const Fixture f;
        BattleConfig battle;
        battle.hurtTime = f.manifest.battle.hurtTime;
        battle.faintBlink = f.manifest.battle.faintBlink;
        CHECK(FaintEffect::seconds(battle) < f.manifest.battle.sendOut);
        CHECK(f.manifest.battle.ending > FloatingTextSystem::kPopupSeconds); // the damage and the exp are read before the dialogue (D186)
        for (const auto &[species, form] : f.content.forms)
        {
            CAPTURE(species);
            const AnimationSet *set = f.assets.find<AnimationSet>(species);
            REQUIRE(set != nullptr);
            REQUIRE(set->clips.contains("hurt"));
            const AnimationSet::Clip &hurt = set->clips.at("hurt");
            CHECK_FALSE(hurt.loop);
            CHECK(std::accumulate(hurt.durations.begin(), hurt.durations.end(), 0.f) <= battle.hurtTime);
        }
    }

    TEST_CASE("the player is a level 5 Squirtle, with its HP from the species and its look from its form")
    {
        Fixture f;
        const EntityID player = f.spawn(f.manifest.player);
        CHECK(f.registry.has<PlayerControlComponent>(player));
        const auto *movement = f.registry.get<FreeMovementComponent>(player);
        REQUIRE(movement != nullptr);
        CHECK(movement->speed == f.manifest.movement.playerSpeed);
        CHECK(movement->sprintMultiplier == f.manifest.movement.sprintMultiplier);
        const auto *creature = f.registry.get<CreatureComponent>(player);
        REQUIRE(creature != nullptr);
        CHECK(f.assets.get(creature->species).name == "Squirtle");
        CHECK(creature->level == 5);
        CHECK_FALSE(f.registry.has<WildComponent>(player));
        const auto *health = f.registry.get<HealthComponent>(player);
        REQUIRE(health != nullptr);
        CHECK(health->currentHP == 19); // base 44 at level 5: 2*44*5/100 + 5 + 10
        CHECK(health->maxHP == 19);
        const auto *stats = f.registry.get<StatsComponent>(player);
        REQUIRE(stats != nullptr);
        CHECK(stats->types[0] == f.assets.handle<TypeInfo>("water"));
        CHECK_FALSE(stats->types[1].valid());
        REQUIRE(f.registry.has<InventoryComponent>(player));
        CHECK(f.registry.get<InventoryComponent>(player)->items.empty());
        // forms/squirtle: its shadow (D64), at the size its height of 0.5 m gives (D208).
        const float scale = f.registry.get<SpriteAssetComponent>(player)->renderScale; // world px for one of the image
        CHECK(scale == doctest::Approx(1.09f * 2.f));
        f.checkCollider(player, {0.f, -9.f * scale, 14.f * scale, 6.f * scale});
        CHECK(f.depth(player) == doctest::Approx(280.f - 11.f * scale)); // the shadow's centre: 11 image px above the frame's bottom
        const auto *animation = f.registry.get<AnimationComponent>(player);
        REQUIRE(animation != nullptr);
        CHECK(animation->clipSet == "squirtle");
    }

    TEST_CASE("game.json sets the health bars' look, and the player and the Bulbasaur anchor their bars at their heads")
    {
        Fixture f;
        const HealthBarConfig &bar = f.manifest.healthBar;
        CHECK(bar.width == 64.f);
        CHECK(bar.height == 4.f);
        CHECK(bar.border == 1.f);
        CHECK(bar.margin == 2.f);
        CHECK(bar.high == Color{64, 200, 72, 255});

        const std::vector<std::pair<std::string, float>> anchors{{f.manifest.player, 32.f}, {"pokemon/bulbasaur", 38.f}};
        for (const auto &[prefab, offset] : anchors)
        {
            CAPTURE(prefab);
            const auto *anchor = f.registry.get<HealthBarAnchorComponent>(f.spawn(prefab));
            REQUIRE(anchor != nullptr);
            CHECK(anchor->offset == offset);
        }
    }

    TEST_CASE("game.json's shadow is the frame of sheets/fx, its image made by make_shadow.py")
    {
        Fixture f; // SessionContent::load has checked the sheet has the frame
        CHECK(f.manifest.shadow.sheet == "fx");
        CHECK(f.manifest.shadow.frame == "shadow");
        const Sheet *fx = f.assets.find<Sheet>("fx");
        REQUIRE(fx != nullptr);
        CHECK(fx->frames.at("shadow") == IntRect{{0, 0}, {22, 8}}); // the outer ring of the PMD shadows
        CHECK(fx->imagePath.ends_with("/textures/fx/shadow.png"));
        CHECK(std::filesystem::exists(fx->imagePath));
    }

    // D114: a flyer in a battle can be hit by every dash; out of one it is above every jump.
    TEST_CASE("flight: the battle height is within every dash's reach, the cruise height above the jump")
    {
        const Fixture f;
        const FlightConfig &flight = f.manifest.flight;
        CHECK(flight.height - flight.bob > f.manifest.jump.height);
        std::size_t dashes = 0;
        f.assets.repository<MoveMetadata>().forEach([&](const std::string &id, const MoveMetadata &move)
        {
            const auto *dash = dynamic_cast<const DashMotion *>(move.motion.get());
            if (!dash || !dash->reach)
                return; // no dash, or one that hits at any height
            CAPTURE(id);
            CHECK(flight.battleHeight + flight.bob < *dash->reach);
            ++dashes;
        });
        CHECK(dashes == 6);
    }

    TEST_CASE("Tackle is a normal physical dash, and every creature of both scenes and the player know it in slot 1")
    {
        Fixture f;
        const MoveMetadata *tackle = f.assets.find<MoveMetadata>("tackle");
        REQUIRE(tackle != nullptr);
        CHECK(tackle->name == "Tackle");
        CHECK(tackle->type == "normal");
        CHECK(tackle->category == MoveCategory::Physical);
        CHECK(tackle->power == 40);
        CHECK(tackle->cooldown == doctest::Approx(0.8f));
        CHECK(tackle->knockback == 0.25f); // D240
        const auto *dash = dynamic_cast<const DashMotion *>(tackle->motion.get());
        REQUIRE(dash != nullptr);
        CHECK(dash->range == 1.f); // tiles (D60)
        CHECK(dash->speed == 14.f);
        REQUIRE(dash->reach.has_value()); // the dodge (D85): a jump at the tell clears it
        CHECK(*dash->reach == 0.25f);
        CHECK(dash->windup == 0.35f);

        const auto tackleHandle = f.assets.handle<MoveMetadata>("tackle");
        const auto knowsTackle = [&](const Registry &registry, EntityID entity)
        {
            const auto *moveset = registry.get<MovesetComponent>(entity);
            REQUIRE(moveset != nullptr);
            CHECK(moveset->count >= 1);
            CHECK(moveset->slots[0] == tackleHandle);
        };

        std::size_t creatures = 0;
        for (const char *id : {"route_1", "viridian_forest"})
        {
            CAPTURE(id);
            Registry world;
            SceneSpawner::spawnEntities(f.scene(id), world, f.content.prefabs);
            for (const EntityID entity : world.collect<CreatureComponent>())
            {
                knowsTackle(world, entity);
                ++creatures;
            }
        }
        CHECK(creatures > 0);
        knowsTackle(f.registry, f.spawn(f.manifest.player));
    }

    TEST_CASE("Surf is a special water wave, in slot 2 of Squirtle and so of the player")
    {
        Fixture f;
        const MoveMetadata *surf = f.assets.find<MoveMetadata>("surf");
        REQUIRE(surf != nullptr);
        CHECK(surf->type == "water");
        CHECK(surf->category == MoveCategory::Special);
        CHECK(surf->power == 90); // as in the Pokemon games (D161)
        const auto *wave = dynamic_cast<const WaveMotion *>(surf->motion.get());
        REQUIRE(wave != nullptr);
        // A front, not an area (D194), which reaches 3 tiles.
        CHECK(wave->depth < wave->width / 4.f);
        CHECK(wave->range + wave->depth == doctest::Approx(3.f));
        // In a battle a flyer hovers within it, as within Tackle's reach.
        CHECK(f.manifest.flight.battleHeight + f.manifest.flight.bob < wave->height);
        // A jump clears it.
        CHECK(wave->height < f.manifest.jump.height);
        // Its foam swells while it travels, and holds the last frame for the rest of the way.
        CHECK(surf->effects.travel == "fx/water/surf-foam");
        const AnimationSet *art = f.assets.find<AnimationSet>(surf->effects.travel);
        REQUIRE(art != nullptr);
        REQUIRE(art->clips.contains(MoveEffects::kTravelClip));
        const AnimationSet::Clip &travel = art->clips.at(MoveEffects::kTravelClip);
        CHECK_FALSE(travel.loop);
        float swell = 0.f;
        for (const float seconds : travel.durations)
            swell += seconds;
        CHECK(swell < wave->range / wave->speed);
        CHECK(swell > 0.9f * wave->range / wave->speed);
        // It runs out where the wave stopped: the end stands as the last frame did.
        REQUIRE(art->clips.contains(MoveEffects::kEndClip));
        CHECK(art->clips.at(MoveEffects::kEndClip).offsetOf(0) == travel.offsetOf(travel.frameCount() - 1));
        // It is let go when the cast's clip does (its impact_ms, D161): at the start of one of its frames.
        const AnimationSet *castArt = f.assets.find<AnimationSet>(surf->effects.cast);
        REQUIRE(castArt != nullptr);
        const AnimationSet::Clip &cast = castArt->clips.at(MoveEffects::kCastClip);
        float release = 0.f;
        for (int frame = 0; frame < 6; ++frame) // water-cast bursts in frame 6
            release += cast.duration(frame);
        CHECK(wave->windup == doctest::Approx(release));
        CHECK(f.assets.find<MoveMetadata>("tackle")->effects.hit == "fx/impacts/hit-spark");
        for (const std::string &id : {std::string("pokemon/squirtle"), std::string(f.manifest.player)})
        {
            CAPTURE(id);
            const auto *moveset = f.registry.get<MovesetComponent>(f.spawn(id));
            REQUIRE(moveset != nullptr);
            REQUIRE(moveset->count == 4);
            CHECK(moveset->slots[1] == f.assets.handle<MoveMetadata>("surf"));
            CHECK(moveset->slots[2] == f.assets.handle<MoveMetadata>("water_gun"));
            CHECK(moveset->slots[3] == f.assets.handle<MoveMetadata>("whirlpool"));
        }
    }

    TEST_CASE("the eight projectiles hit everyone on the ground or hovering, a jump clears them, and they leave when their cast lets go")
    {
        Fixture f;
        struct Expected
        {
            const char *id;
            const char *type;
            MoveCategory category;
            int power;
            int releaseFrame; // where its cast's clip lets go (its impact_ms, D161); -1: it has none
        };
        const auto &flight = f.manifest.flight;
        for (const Expected &want : {Expected{"ember", "fire", MoveCategory::Special, 40, 8},
                                     Expected{"water_gun", "water", MoveCategory::Special, 40, 6},
                                     Expected{"seed_bomb", "grass", MoveCategory::Physical, 80, 6},
                                     Expected{"acid", "poison", MoveCategory::Special, 40, 6},
                                     Expected{"thunder_shock", "electric", MoveCategory::Special, 40, 8},
                                     Expected{"ice_shard", "ice", MoveCategory::Physical, 40, 8},
                                     Expected{"dragon_pulse", "dragon", MoveCategory::Special, 85, 6},
                                     Expected{"rock_throw", "rock", MoveCategory::Physical, 50, -1}})
        {
            CAPTURE(want.id);
            const MoveMetadata *move = f.assets.find<MoveMetadata>(want.id);
            REQUIRE(move != nullptr);
            CHECK(move->type == want.type);
            CHECK(move->category == want.category);
            CHECK(move->power == want.power);
            const auto *projectile = dynamic_cast<const ProjectileMotion *>(move->motion.get());
            REQUIRE(projectile != nullptr);
            const float bottom = projectile->height - projectile->size / 2.f;
            const float top = projectile->height + projectile->size / 2.f;
            CHECK(bottom > 0.f);
            CHECK(top > flight.battleHeight + flight.bob); // a flyer's feet are below its top
            CHECK(top < f.manifest.jump.height);           // a jump clears it

            CHECK(move->effects.cast.empty() == (want.releaseFrame < 0));
            CHECK(projectile->windup >= 0.35f); // the tell, as long as Tackle's
            if (want.releaseFrame >= 0)
            {
                const AnimationSet *cast = f.assets.find<AnimationSet>(move->effects.cast);
                REQUIRE(cast != nullptr);
                float release = 0.f;
                for (int frame = 0; frame < want.releaseFrame; ++frame)
                    release += cast->clips.at(MoveEffects::kCastClip).duration(frame);
                CHECK(projectile->windup == doctest::Approx(release));
            }
            const AnimationSet *travel = f.assets.find<AnimationSet>(move->effects.travel);
            REQUIRE(travel != nullptr);
            CHECK(travel->clips.at(MoveEffects::kTravelClip).loop);
            CHECK_FALSE(move->effects.impact.empty());

            // Every Pokemon's body is tall enough to be hit, also by a flyer's, which is the highest.
            f.assets.repository<Species>().forEach([&](const std::string &id, const Species &)
            {
                CAPTURE(id);
                const auto *box = f.registry.get<CollisionComponent>(f.spawn("pokemon/" + id));
                REQUIRE(box != nullptr);
                CHECK(box->sizeZ > (bottom + flight.battleHeight + flight.bob) * GameConfig{}.tileSize);
            });
        }
    }

    TEST_CASE("Lava Plume and Whirlpool are bursts and Flamethrower a cone: a jump clears them, a hoverer is hit by all but Whirlpool, and their art fits")
    {
        Fixture f;
        const auto &flight = f.manifest.flight;
        const auto secondsTo = [](const AnimationSet::Clip &clip, int frames)
        {
            float seconds = 0.f;
            for (int frame = 0; frame < frames; ++frame)
                seconds += clip.duration(frame);
            return seconds;
        };
        const auto checkMove = [&](const MoveMetadata &move, const char *type, int power, float height, float windup,
                                   int releaseFrame)
        {
            CHECK(move.type == type);
            CHECK(move.category == MoveCategory::Special);
            CHECK(move.power == power);
            CHECK(height < f.manifest.jump.height);
            const AnimationSet *cast = f.assets.find<AnimationSet>(move.effects.cast);
            REQUIRE(cast != nullptr);
            CHECK(windup == doctest::Approx(secondsTo(cast->clips.at(MoveEffects::kCastClip), releaseFrame)));
        };
        const auto burstOf = [&](const char *id) -> const BurstMotion &
        {
            const auto *burst = dynamic_cast<const BurstMotion *>(f.assets.find<MoveMetadata>(id)->motion.get());
            REQUIRE(burst != nullptr);
            return *burst;
        };

        const MoveMetadata &plume = *f.assets.find<MoveMetadata>("lava_plume");
        const BurstMotion &fire = burstOf("lava_plume");
        checkMove(plume, "fire", 80, fire.height, fire.windup, 8);
        CHECK_FALSE(fire.range.has_value()); // around its user
        CHECK_FALSE(fire.groundOnly);
        CHECK(fire.height > flight.battleHeight + flight.bob); // a hoverer is hit
        const auto &nova = f.assets.find<AnimationSet>(plume.effects.burst)->clips.at(MoveEffects::kBurstClip);
        CHECK(fire.delay == doctest::Approx(secondsTo(nova, 2)));             // the ring starts (its impact_ms)
        CHECK(fire.delay + fire.grow == doctest::Approx(secondsTo(nova, 8))); // and is at its widest

        const MoveMetadata &pool = *f.assets.find<MoveMetadata>("whirlpool");
        const BurstMotion &water = burstOf("whirlpool");
        checkMove(pool, "water", 35, water.height, water.windup, 6);
        CHECK(water.range.has_value()); // at the aim
        CHECK(water.groundOnly);        // a hoverer isn't hit, however low it bobs (D178)
        CHECK((flight.battleHeight - flight.bob) * GameConfig{}.tileSize > BurstSystem::kGroundTolerance);
        const auto &whirl = f.assets.find<AnimationSet>(pool.effects.burst)->clips.at(MoveEffects::kBurstClip);
        CHECK_FALSE(whirl.loop); // though the pack's effect does
        CHECK(water.delay == doctest::Approx(secondsTo(whirl, 5))); // its crest is highest

        const MoveMetadata &thrower = *f.assets.find<MoveMetadata>("flamethrower");
        const auto *cone = dynamic_cast<const ConeMotion *>(thrower.motion.get());
        REQUIRE(cone != nullptr);
        checkMove(thrower, "fire", 90, cone->height, cone->windup, 8);
        CHECK(cone->height > flight.battleHeight + flight.bob); // a hoverer is hit
        const auto &breath = f.assets.find<AnimationSet>(thrower.effects.travel)->clips;
        const auto &jet = breath.at(MoveEffects::kTravelClip);
        CHECK(cone->duration == doctest::Approx(secondsTo(jet, jet.frameCount())));
        CHECK(breath.contains(MoveEffects::kEndClip));
        CHECK(cone->range / cone->speed < cone->duration); // it comes all the way out
    }

    // docs/20_wild_pokemon WP03, D221.
    TEST_CASE("Bug Bite, Force Palm, Bite, Metal Claw and Wing Attack are dashes with Tackle's tell and dodge, and an art where they hit")
    {
        const Fixture f;
        struct Expected
        {
            const char *id;
            const char *type;
            int power;
        };
        const auto *tackle = dynamic_cast<const DashMotion *>(f.assets.find<MoveMetadata>("tackle")->motion.get());
        REQUIRE(tackle != nullptr);
        for (const Expected &want : {Expected{"bug_bite", "bug", 60}, Expected{"force_palm", "fighting", 60},
                                     Expected{"bite", "dark", 60}, Expected{"metal_claw", "steel", 50},
                                     Expected{"wing_attack", "flying", 60}})
        {
            CAPTURE(want.id);
            const MoveMetadata *move = f.assets.find<MoveMetadata>(want.id);
            REQUIRE(move != nullptr);
            CHECK(move->type == want.type);
            CHECK(move->category == MoveCategory::Physical);
            CHECK(move->power == want.power);
            CHECK(move->cooldown > f.assets.find<MoveMetadata>("tackle")->cooldown); // it is stronger
            const auto *dash = dynamic_cast<const DashMotion *>(move->motion.get());
            REQUIRE(dash != nullptr);
            CHECK(dash->windup == tackle->windup);
            CHECK(dash->reach == tackle->reach);
            CHECK_FALSE(move->effects.hit.empty());
        }
    }

    TEST_CASE("Bulldoze is a burst around its user that hits only who stands on the ground, as its art spreads")
    {
        const Fixture f;
        const MoveMetadata *move = f.assets.find<MoveMetadata>("bulldoze");
        REQUIRE(move != nullptr);
        CHECK(move->type == "ground");
        CHECK(move->category == MoveCategory::Physical);
        CHECK(move->power == 60);
        const auto *burst = dynamic_cast<const BurstMotion *>(move->motion.get());
        REQUIRE(burst != nullptr);
        CHECK_FALSE(burst->range.has_value()); // around its user
        CHECK(burst->groundOnly);
        const auto &slam = f.assets.find<AnimationSet>(move->effects.burst)->clips.at(MoveEffects::kBurstClip);
        CHECK(burst->delay == doctest::Approx(slam.duration(0))); // a flash, then the ring starts
        float widest = 0.f;
        for (int frame = 0; frame < 4; ++frame)
            widest += slam.duration(frame);
        CHECK(burst->delay + burst->grow == doctest::Approx(widest));
        // A jump at the tell is still in the air when it has spread.
        CHECK(burst->delay + burst->grow < f.manifest.jump.airTime);
    }

    TEST_CASE("every type has a move, every move is known, and every Pokemon knows Tackle first and a move of its own type")
    {
        const Fixture f;
        std::map<std::string, int> ofType;
        std::map<std::string, int> known;
        f.assets.repository<MoveMetadata>().forEach([&](const std::string &id, const MoveMetadata &move)
        {
            ++ofType[move.type];
            known[id] = 0;
        });
        f.assets.repository<TypeInfo>().forEach([&](const std::string &id, const TypeInfo &)
        {
            CAPTURE(id);
            CHECK(ofType.contains(id));
        });
        f.assets.repository<Species>().forEach([&](const std::string &id, const Species &species)
        {
            CAPTURE(id);
            REQUIRE_FALSE(species.moves.empty());
            CHECK(species.moves.front() == "tackle");
            CHECK(std::ranges::any_of(species.moves, [&](const std::string &name)
            { return std::ranges::count(species.types, f.assets.find<MoveMetadata>(name)->type) > 0; }));
            for (const std::string &name : species.moves)
                ++known[name];
        });
        for (const auto &[id, count] : known)
        {
            CAPTURE(id);
            CHECK(count > 0);
        }
    }

    TEST_CASE("the Bulbasaur wanders, and a placement can set its level and tiles")
    {
        Fixture f;
        const EntityID wild = f.spawn("pokemon/bulbasaur");
        REQUIRE(f.registry.has<WanderAIComponent>(wild));
        REQUIRE(f.registry.has<FreeMovementComponent>(wild)); // its speed (D97)
        CHECK(f.registry.get<FreeMovementComponent>(wild)->speed == f.manifest.movement.npcSpeed);
        CHECK(f.registry.has<ActorIntentComponent>(wild));
        CHECK(f.registry.has<WildComponent>(wild));
        const auto *creature = f.registry.get<CreatureComponent>(wild);
        REQUIRE(creature != nullptr);
        CHECK(creature->species == f.assets.handle<Species>("bulbasaur"));
        CHECK(creature->level == 5);
        CHECK(f.registry.get<HealthComponent>(wild)->maxHP == 19); // base 45 at level 5
        const auto *stats = f.registry.get<StatsComponent>(wild);
        REQUIRE(stats != nullptr);
        CHECK(stats->types[0] == f.assets.handle<TypeInfo>("grass"));
        CHECK(stats->types[1] == f.assets.handle<TypeInfo>("poison"));
        // Its shadow, from scripts/import_pokemon.py, at the size its height of 0.7 m gives (D208).
        const float scale = f.registry.get<SpriteAssetComponent>(wild)->renderScale; // world px for one of the image
        CHECK(scale == doctest::Approx(1.32f * 2.f));
        f.checkCollider(wild, {0.f, -13.f * scale, 14.f * scale, 6.f * scale});
        CHECK(f.depth(wild) == doctest::Approx(280.f - 15.f * scale)); // the shadow's centre: 15 image px above the frame's bottom

        const EntityID placed = f.place(
            "pokemon/bulbasaur", R"({"creature": {"level": [8, 8]}, "wander": {"allowedTiles": [[1, 2], [2, 2]]}})");
        CHECK(f.registry.get<CreatureComponent>(placed)->species == f.assets.handle<Species>("bulbasaur"));
        CHECK(f.registry.get<CreatureComponent>(placed)->level == 8);
        CHECK(f.registry.get<HealthComponent>(placed)->maxHP == 25); // base 45 at level 8
        const auto *tiles = f.registry.get<TileRestrictionComponent>(placed);
        REQUIRE(tiles != nullptr);
        CHECK(tiles->allowedTiles.size() == 2);
        CHECK(tiles->isAllowed(1, 2));
        CHECK_FALSE(tiles->isAllowed(3, 3));
    }

    // scripts/import_pokemon.py makes them: a folder without them means the script wasn't run.
    TEST_CASE("a team's Pokemon walks as fast as a wild one, but isn't wild, doesn't wander and offers nothing (D157)")
    {
        Fixture f;
        const EntityID member =
            f.place(SessionContent::kTeamMember, R"({"creature": {"species": "charmander", "level": [5, 5]}})");
        const EntityID wild = f.spawn("pokemon/charmander");
        REQUIRE(f.registry.has<FreeMovementComponent>(member));
        REQUIRE(f.registry.has<FreeMovementComponent>(wild));
        CHECK(f.registry.get<FreeMovementComponent>(member)->speed ==
              f.registry.get<FreeMovementComponent>(wild)->speed);
        CHECK_FALSE(f.registry.has<WildComponent>(member));
        CHECK_FALSE(f.registry.has<WanderAIComponent>(member));
        CHECK_FALSE(f.registry.has<InteractableComponent>(member));
    }

    TEST_CASE("every Pokemon sprite folder has its animation set, a wild prefab pokemon/<id>, a form forms/<id> and a species")
    {
        Fixture f;
        std::vector<std::string> ids;
        for (const auto &entry : std::filesystem::directory_iterator(std::filesystem::path(GAME_ASSETS_DIR) / "textures" / "pokemon"))
            if (entry.is_directory() && std::filesystem::exists(entry.path() / "AnimData.xml"))
                ids.push_back(entry.path().filename().string());
        std::ranges::sort(ids);
        CHECK(ids.size() >= 10); // the nine Gen 1 starters, politoed

        for (const std::string &id : ids)
        {
            CAPTURE(id);
            const AnimationSet *set = f.assets.find<AnimationSet>(id);
            REQUIRE(set != nullptr);
            CHECK(set->clips.contains("idle"));
            CHECK(set->clips.contains("walk"));
            CHECK(set->clips.contains("run"));
            REQUIRE(f.assets.find<Species>(id) != nullptr);

            const EntityID wild = f.spawn("pokemon/" + id);
            const auto *creature = f.registry.get<CreatureComponent>(wild);
            REQUIRE(creature != nullptr);
            CHECK(creature->species == f.assets.handle<Species>(id));
            CHECK(f.registry.has<WildComponent>(wild));
            CHECK(f.registry.has<WanderAIComponent>(wild));
            CHECK(f.registry.has<HealthBarAnchorComponent>(wild));
            const auto *animation = f.registry.get<AnimationComponent>(wild);
            REQUIRE(animation != nullptr);
            const auto *sprite = f.registry.get<SpriteAssetComponent>(wild);
            const std::string setId = !animation->clipSet.empty() ? animation->clipSet : (sprite ? sprite->assetId : "");
            CHECK(setId == id);
            const auto *box = f.registry.get<CollisionComponent>(wild);
            REQUIRE(box != nullptr);
            CHECK(box->width > 0.f);
            CHECK(box->height > 0.f);

            // The form is the wild prefab's look without its wildness (D64). Copies: spawning the form adds to
            // the same pools, which invalidates the pointers above.
            const std::string wildSet = animation->clipSet;
            const CollisionComponent wildBox = *box;
            const float wildBar = f.registry.get<HealthBarAnchorComponent>(wild)->offset;
            const EntityID form = f.spawn("forms/" + id);
            CHECK_FALSE(f.registry.has<CreatureComponent>(form));
            CHECK_FALSE(f.registry.has<WildComponent>(form));
            CHECK_FALSE(f.registry.has<WanderAIComponent>(form));
            CHECK(f.registry.get<AnimationComponent>(form)->clipSet == wildSet);
            const auto *formBox = f.registry.get<CollisionComponent>(form);
            REQUIRE(formBox != nullptr);
            f.checkCollider(form, wildBox);
            CHECK(f.depth(form) == f.depth(wild));
            REQUIRE(f.registry.has<HealthBarAnchorComponent>(form));
            CHECK(f.registry.get<HealthBarAnchorComponent>(form)->offset == wildBar);
        }
    }

    TEST_CASE("the starters evolve at 7 and 10, level on the medium slow curve, and every species has a form")
    {
        const Fixture f;
        const std::vector<std::pair<std::string, int>> yields{
            {"bulbasaur", 64},  {"ivysaur", 142},   {"venusaur", 236},  {"charmander", 62}, {"charmeleon", 142},
            {"charizard", 240}, {"squirtle", 63},   {"wartortle", 142}, {"blastoise", 239}, {"politoed", 225}};
        for (const auto &[id, baseExp] : yields)
        {
            CAPTURE(id);
            const Species *species = f.assets.find<Species>(id);
            REQUIRE(species != nullptr);
            CHECK(species->baseExp == baseExp);
            CHECK(species->growth == Growth::MediumSlow);
            CHECK(f.content.forms.contains(id));
        }

        const std::vector<std::tuple<std::string, std::string, int>> chains{
            {"bulbasaur", "ivysaur", 7},  {"ivysaur", "venusaur", 10},   {"charmander", "charmeleon", 7},
            {"charmeleon", "charizard", 10}, {"squirtle", "wartortle", 7}, {"wartortle", "blastoise", 10}};
        for (const auto &[from, into, level] : chains)
        {
            CAPTURE(from);
            const auto &evolution = f.assets.find<Species>(from)->evolution;
            REQUIRE(evolution.has_value());
            CHECK(evolution->into == into);
            CHECK(evolution->level == level);
        }
        for (const char *last : {"venusaur", "charizard", "blastoise", "politoed"})
            CHECK_FALSE(f.assets.find<Species>(last)->evolution.has_value());
    }

    TEST_CASE("Spearow and Fearow are normal and flying, with their stats, yields and curve, and hover in the air")
    {
        const Fixture f;
        struct Expected
        {
            const char *id;
            BaseStats base;
            int baseExp;
        };
        const std::vector<Expected> expected{{"spearow", {40, 60, 30, 31, 31, 70}, 52},
                                             {"fearow", {65, 90, 65, 61, 61, 100}, 155}};
        for (const Expected &bird : expected)
        {
            CAPTURE(bird.id);
            const Species *species = f.assets.find<Species>(bird.id);
            REQUIRE(species != nullptr);
            CHECK(species->types == std::vector<std::string>{"normal", "flying"});
            CHECK(species->base.hp == bird.base.hp);
            CHECK(species->base.attack == bird.base.attack);
            CHECK(species->base.defense == bird.base.defense);
            CHECK(species->base.spAttack == bird.base.spAttack);
            CHECK(species->base.spDefense == bird.base.spDefense);
            CHECK(species->base.speed == bird.base.speed);
            CHECK(species->moves == std::vector<std::string>{"tackle"});
            CHECK(species->baseExp == bird.baseExp);
            CHECK(species->growth == Growth::MediumFast);
            CHECK_FALSE(species->evolution.has_value()); // no Spearow → Fearow yet (D117)

            const AnimationSet *set = f.assets.find<AnimationSet>(bird.id);
            REQUIRE(set != nullptr);
            const auto hover = set->clips.find("hover"); // from Hover, by scripts/import_pokemon.py (D115)
            REQUIRE(hover != set->clips.end());
            CHECK(hover->second.loop);
        }
    }

    // Swarm W04: four Spearow led by a Fearow in the east; all of them fly, and land and take off again.
    // Group battle G05: they fight together, three at a time.
    TEST_CASE("the swarm of viridian_forest flies and fights together, led by the Fearow, which battles - the Spearow ambush")
    {
        Fixture f;
        Registry world;
        SceneSpawner::spawnEntities(f.scene("viridian_forest"), world, f.content.prefabs);
        const float tile = GameConfig{}.tileSize;

        std::map<std::string, EntityID> flyers; // by target key
        world.each<InteractableComponent>([&](EntityID id, const InteractableComponent &interactable)
        {
            const auto *locomotion = world.get<LocomotionComponent>(id);
            if (!locomotion || kindOf(locomotion->mode) != LocomotionKind::Flying)
                return;
            CAPTURE(interactable.targetKey);
            flyers.emplace(interactable.targetKey, id);
            CHECK(locomotion->modes.has(LocomotionKind::OnFoot));
            CHECK(world.has<WildComponent>(id));
            CHECK_FALSE(world.has<TileRestrictionComponent>(id)); // the territory holds it
            REQUIRE(interactable.options.size() == 1);
            const auto *creature = world.get<CreatureComponent>(id);
            REQUIRE(creature != nullptr);
            if (interactable.targetKey == "viridian_forest/fearow_1")
            {
                CHECK(creature->species == f.assets.handle<Species>("fearow"));
                CHECK(interactable.options[0].interactionId == "swarm_battle");
                CHECK(interactable.options[0].trigger == InteractableComponent::Trigger::Press); // D128
                return;
            }
            CHECK(creature->species == f.assets.handle<Species>("spearow"));
            CHECK(interactable.options[0].interactionId == "swarm_ambush");
            CHECK(interactable.options[0].trigger == InteractableComponent::Trigger::Proximity);
            CHECK(interactable.options[0].radius == doctest::Approx(1.25f * tile));
        });
        REQUIRE(flyers.size() == 5);

        const std::vector<EntityID> swarms = world.collect<SwarmComponent>();
        REQUIRE(swarms.size() == 1);
        const SwarmComponent &swarm = *world.get<SwarmComponent>(swarms[0]);
        CHECK(swarm.leader == flyers["viridian_forest/fearow_1"]);
        CHECK(swarm.members ==
              std::vector<EntityID>{flyers["viridian_forest/spearow_1"], flyers["viridian_forest/spearow_2"],
                                    flyers["viridian_forest/spearow_3"], flyers["viridian_forest/spearow_4"]});
        CHECK(swarm.fightAtOnce == 3); // D127

        // The territory is x 6-10, y 2.4375-3.9375 tiles, and everyone starts in it.
        const auto inTerritory = [&](Vec2f point) { return SwarmSystem::clampToTerritory(world, swarms[0], point); };
        CHECK(inTerritory({0.f, 0.f}) == Vec2f{6.f * tile, 2.4375f * tile});
        CHECK(inTerritory({11.f * tile, 7.f * tile}) == Vec2f{10.f * tile, 3.9375f * tile});
        for (const auto &[key, id] : flyers)
        {
            CAPTURE(key);
            const auto &position = *world.get<PositionComponent>(id);
            const Vec2f at{position.x, position.y};
            CHECK(inTerritory(at) == at);
        }

        // At its top edge a hovering bird is still drawn inside the map: a frame stands on its bottom centre.
        const FlightConfig &flight = f.manifest.flight;
        for (const char *bird : {"fearow", "spearow"})
        {
            CAPTURE(bird);
            const AnimationSet *set = f.assets.find<AnimationSet>(bird);
            REQUIRE(set != nullptr);
            const AnimationSet::Clip &hover = set->clips.at("hover");
            const EntityID form = f.spawn(std::string("forms/") + bird);
            const float head = (static_cast<float>(hover.frameSize.y) - hover.offset.y) *
                               f.registry.get<SpriteAssetComponent>(form)->renderScale;
            CHECK((flight.height + flight.bob) * tile + head <= inTerritory({0.f, 0.f}).y);
        }

        // No Spearow at rest can ambush a player who has just arrived.
        const SpawnPoint arrival = f.scene("viridian_forest").spawns.at("from_route_1");
        const Vec2f nearest = inTerritory({arrival.x, arrival.y});
        CHECK(std::hypot(arrival.x - nearest.x, arrival.y - nearest.y) > 1.25f * tile);
    }

    // Trainer battle T08: the first led team (D156, D157), leader first, then its members in this order.
    TEST_CASE("the Politoed of viridian_forest leads a Charmander and a Bulbasaur, in the field beside it")
    {
        const Fixture f;
        const Scene &forest = f.scene("viridian_forest");
        const auto placed = std::ranges::find(forest.entities, "politoed_1", &Scene::Entity::id);
        REQUIRE(placed != forest.entities.end());
        const auto *leader = placed->components.find<CreatureDef>();
        REQUIRE(leader != nullptr);
        CHECK(leader->species == "politoed");
        CHECK(leader->level.min == 7);
        CHECK(leader->level.max == 7);

        const auto *team = placed->components.find<TeamDef>();
        REQUIRE(team != nullptr);
        CHECK(team->field == "meadow_field");

        // What the stage makes the members from.
        REQUIRE(f.content.teams.size() == 1);
        const auto &members = f.content.teams.at("viridian_forest/politoed_1");
        const std::vector<std::pair<std::string, int>> expected{{"charmander", 5}, {"bulbasaur", 6}};
        REQUIRE(members.size() == expected.size());
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            CAPTURE(i);
            const auto *member = members[i].find<CreatureDef>();
            REQUIRE(member != nullptr);
            CHECK(member->species == expected[i].first);
            CHECK(member->level.min == expected[i].second);
            CHECK(member->level.max == expected[i].second);
        }

        Registry world;
        SceneSpawner::spawnEntities(forest, world, f.content.prefabs);
        const std::vector<EntityID> leaders = world.collect<TeamComponent>();
        REQUIRE(leaders.size() == 1);
        CHECK(world.get<TeamComponent>(leaders[0])->field == forest.areas.at("meadow_field"));
        CHECK_FALSE(world.has<WildComponent>(leaders[0]));     // it is there again after a battle
        CHECK_FALSE(world.has<WanderAIComponent>(leaders[0])); // it stands in its place, and walks only in the battle
        REQUIRE(world.has<FreeMovementComponent>(leaders[0]));
        CHECK(world.get<FreeMovementComponent>(leaders[0])->speed == f.manifest.movement.npcSpeed); // as the members and the wild ones
        const auto *interactable = world.get<InteractableComponent>(leaders[0]);
        REQUIRE(interactable != nullptr);
        CHECK(interactable->targetKey == "viridian_forest/politoed_1");
        CHECK(interactable->name == "Politoed");
        REQUIRE(interactable->options.size() == 1);
        CHECK(interactable->options[0].interactionId == "teams/politoed_battle");
        CHECK(interactable->options[0].trigger == InteractableComponent::Trigger::Press);
    }

    // D154: after a loss it fights again, after a win it only talks.
    TEST_CASE("teams/politoed_battle is repeatable, asks \"beaten\", and has a line for before, won, lost and beaten")
    {
        const Fixture f;
        const auto lineOf = [](const InteractionStep &step)
        {
            const auto *dialogue = dynamic_cast<const DialogueStep *>(&step);
            REQUIRE(dialogue != nullptr);
            return dialogue->text;
        };
        const auto *script = f.assets.find<InteractionAssetMetadata>("teams/politoed_battle");
        REQUIRE(script != nullptr);
        CHECK(script->repeatable);
        REQUIRE(script->steps.size() == 1);
        const auto *visit = dynamic_cast<const IfStep *>(script->steps[0].get());
        REQUIRE(visit != nullptr);
        const auto *condition = std::get_if<BeatenCondition>(&visit->condition);
        REQUIRE(condition != nullptr);
        CHECK(condition->beaten);
        REQUIRE(visit->thenSteps.size() == 1);
        CHECK(lineOf(*visit->thenSteps[0]) == "You two are strong!");

        REQUIRE(visit->elseSteps.size() == 2);
        CHECK(lineOf(*visit->elseSteps[0]) == "Let's see what you can do!");
        const auto *battle = dynamic_cast<const BattleStep *>(visit->elseSteps[1].get());
        REQUIRE(battle != nullptr);
        REQUIRE(battle->won.size() == 1);
        CHECK(lineOf(*battle->won[0]) == "Well fought!");
        REQUIRE(battle->lost.size() == 1);
        CHECK(lineOf(*battle->lost[0]) == "Come back when you're ready.");
        CHECK(battle->fled.empty()); // nobody runs from it (D143)
    }

    TEST_CASE("the Politoed's field fits the view, with no prop in it and room for both sides at their places")
    {
        Fixture f;
        const GameConfig game;
        Registry world;
        SceneSpawner::spawnEntities(f.scene("viridian_forest"), world, f.content.prefabs);
        const std::vector<EntityID> leaders = world.collect<TeamComponent>();
        REQUIRE(leaders.size() == 1);
        const FloatRect field = world.get<TeamComponent>(leaders[0])->field;
        CHECK(field.size.x <= game.cameraViewWidth()); // then the camera rests on its middle (D152)
        CHECK(field.size.y <= game.cameraViewHeight());

        // Who fights there: the player as what it starts as or evolves into, the leader and its team.
        const auto &leaderAt = *world.get<PositionComponent>(leaders[0]);
        const BattleVenue venue = BattleVenue::inField(field, {leaderAt.x, leaderAt.y});
        std::vector<std::pair<std::string, Vec2f>> fighters{{"politoed", venue.opponentPlace}};
        for (const auto &member : f.content.teams.at("viridian_forest/politoed_1"))
            fighters.emplace_back(member.find<CreatureDef>()->species, venue.opponentPlace);
        REQUIRE(f.content.player.find<CreatureDef>() != nullptr);
        std::optional<std::string> player = f.content.player.find<CreatureDef>()->species;
        while (player)
        {
            fighters.emplace_back(*player, venue.playerPlace);
            const Species &species = *f.assets.find<Species>(*player);
            player = species.evolution ? std::optional<std::string>(species.evolution->into) : std::nullopt;
        }
        CHECK(fighters.size() == 6);

        // What stays during the battle: every solid box but the creatures' and the NPCs' (D144).
        std::vector<AABB> props;
        for (const EntityID id : world.collect<CollisionComponent>())
            if (world.get<CollisionComponent>(id)->solid && !world.has<CreatureComponent>(id) &&
                !world.has<NpcComponent>(id))
                props.push_back(*Boxes::boxOf(world, id));
        REQUIRE_FALSE(props.empty());
        // Opponents don't walk round anything, so nothing at all stands in the field, not only at the places.
        for (const AABB &prop : props)
            CHECK_FALSE(venue.area.overlapsBox(prop));

        // The camera rests on the field's middle, but doesn't leave the map.
        const float viewTop = std::max(0.f, venue.area.center.y - game.cameraViewHeight() / 2.f);
        for (const auto &[species, place] : fighters)
        {
            CAPTURE(species);
            const EntityID form = f.spawn("forms/" + species);
            const auto *box = f.registry.get<CollisionComponent>(form);
            REQUIRE(box != nullptr);
            const AABB there = box->resolve(place.x, place.y);
            CHECK(venue.area.containsBox(there));
            for (const AABB &prop : props)
                CHECK_FALSE(there.intersects(prop));

            // As far up as it can walk its health bar is still in view.
            const float highest = field.position.y + box->height - box->offsetY;
            const float anchor = headHeight(nullptr, f.registry.get<SpriteAssetComponent>(form),
                                            f.registry.get<HealthBarAnchorComponent>(form));
            const auto bar = HealthBarRenderer::barRects({place.x, highest}, anchor, 1.f, f.manifest.healthBar);
            CHECK(bar.border.position.y >= viewTop);
        }
    }

    TEST_CASE("the Politoed stands free, inside the map and out of the reach of the flock's ambush")
    {
        const Fixture f;
        const float tile = GameConfig{}.tileSize;
        const Scene &forest = f.scene("viridian_forest");
        Registry world;
        SceneSpawner::spawnEntities(forest, world, f.content.prefabs);
        const std::vector<EntityID> leaders = world.collect<TeamComponent>();
        REQUIRE(leaders.size() == 1);
        const auto box = Boxes::boxOf(world, leaders[0]);
        REQUIRE(box.has_value());
        CHECK(forest.map.inBounds(*box));
        for (const EntityID other : world.collect<CollisionComponent>())
        {
            if (other == leaders[0] || !world.get<CollisionComponent>(other)->solid)
                continue;
            CAPTURE(other.index);
            CHECK_FALSE(box->intersects(*Boxes::boxOf(world, other)));
        }

        // Whoever talks to it stands right beside it: a tile more than the ambush's radius is plenty.
        const std::vector<EntityID> swarms = world.collect<SwarmComponent>();
        REQUIRE(swarms.size() == 1);
        float radius = 0.f;
        for (const EntityID member : world.get<SwarmComponent>(swarms[0])->members)
            for (const InteractableComponent::Option &option : world.get<InteractableComponent>(member)->options)
                radius = std::max(radius, option.radius);
        REQUIRE(radius > 0.f);
        const auto &at = *world.get<PositionComponent>(leaders[0]);
        const Vec2f nearest = SwarmSystem::clampToTerritory(world, swarms[0], {at.x, at.y});
        CHECK(std::hypot(at.x - nearest.x, at.y - nearest.y) > radius + tile);
    }

    TEST_CASE("the nine starters have their types, and Charizard flies")
    {
        const Fixture f;
        const std::vector<std::pair<std::string, std::vector<std::string>>> expected{
            {"bulbasaur", {"grass", "poison"}}, {"ivysaur", {"grass", "poison"}}, {"venusaur", {"grass", "poison"}},
            {"charmander", {"fire"}},           {"charmeleon", {"fire"}},         {"charizard", {"fire", "flying"}},
            {"squirtle", {"water"}},            {"wartortle", {"water"}},         {"blastoise", {"water"}}};
        for (const auto &[id, types] : expected)
        {
            CAPTURE(id);
            const Species *species = f.assets.find<Species>(id);
            REQUIRE(species != nullptr);
            CHECK(species->types == types);
            std::vector<std::string> moves{"tackle"}; // slot 1
            if (id == "squirtle")
                moves.push_back("surf");
            if (types[0] == "water")
                moves.insert(moves.end(), {"water_gun", "whirlpool"});
            else if (types[0] == "fire")
                moves.insert(moves.end(), {"ember", "lava_plume", "flamethrower"});
            else
                moves.insert(moves.end(), {"seed_bomb", "acid"});
            CHECK(species->moves == moves);
            CHECK(species->base.hp != 50); // filled in, not the importer's stub
        }
        CHECK(f.assets.find<Species>("charizard")->base.spAttack == 109);

        const TypeInfo *grass = f.assets.find<TypeInfo>("grass");
        const TypeInfo *flying = f.assets.find<TypeInfo>("flying");
        REQUIRE(grass != nullptr);
        REQUIRE(flying != nullptr);
        CHECK(grass->multiplierAgainst("flying") == 0.5f);
        CHECK(flying->multiplierAgainst("grass") == 2.f);
        CHECK(flying->multiplierAgainst("fire") == 1.f);
    }

    // docs/20_wild_pokemon, POKEMON.md §4 and §5.
    TEST_CASE("the wild Pokemon of the biomes have their types and evolutions, and the type chart has all fifteen types")
    {
        const Fixture f;
        struct Expected
        {
            const char *id;
            std::vector<std::string> types;
            const char *into; // "": it doesn't evolve
        };
        for (const Expected &want : {Expected{"mareep", {"electric"}, "flaaffy"}, Expected{"scyther", {"bug", "flying"}, "scizor"},
                                     Expected{"croagunk", {"poison", "fighting"}, "toxicroak"},
                                     Expected{"swinub", {"ice", "ground"}, "piloswine"}, Expected{"dratini", {"dragon"}, "dragonair"},
                                     Expected{"aron", {"steel", "rock"}, "lairon"}, Expected{"houndour", {"dark", "fire"}, "houndoom"},
                                     Expected{"sentret", {"normal"}, "furret"}, Expected{"lotad", {"water", "grass"}, "lombre"},
                                     Expected{"onix", {"rock", "ground"}, ""}, Expected{"snorlax", {"normal"}, ""}})
        {
            CAPTURE(want.id);
            const Species *species = f.assets.find<Species>(want.id);
            REQUIRE(species != nullptr);
            CHECK(species->types == want.types);
            CHECK((species->evolution ? species->evolution->into : "") == want.into);
        }

        std::size_t types = 0;
        f.assets.repository<TypeInfo>().forEach([&](const std::string &, const TypeInfo &) { ++types; });
        CHECK(types == 15);
        const auto against = [&](const char *attacking, const char *defending)
        { return f.assets.find<TypeInfo>(attacking)->multiplierAgainst(defending); };
        CHECK(against("electric", "ground") == 0.f);
        CHECK(against("ground", "flying") == 0.f);
        CHECK(against("poison", "steel") == 0.f);
        CHECK(against("ice", "dragon") == 2.f);
        CHECK(against("fighting", "dark") == 2.f);
        CHECK(against("bug", "dark") == 2.f);
        CHECK(against("water", "rock") == 2.f);
        CHECK(against("normal", "steel") == 0.5f);
        CHECK(against("dragon", "steel") == 0.5f);
        CHECK(against("rock", "normal") == 1.f);
    }

    // D208, D220: import_pokemon.py makes the size of a form from its species' height.
    TEST_CASE("every Pokemon has its size by its height: less than twice its art, and narrower than a path")
    {
        Fixture f;
        const float tile = GameConfig{}.tileSize;
        const auto scaleOf = [&](const std::string &id)
        {
            const float artScale = f.assets.find<AnimationSet>(id)->scale;
            return f.registry.get<SpriteAssetComponent>(f.spawn("forms/" + id))->renderScale / artScale;
        };
        const float squirtleWidth = f.registry.get<CollisionComponent>(f.spawn("forms/squirtle"))->width;
        f.assets.repository<Species>().forEach([&](const std::string &id, const Species &species)
        {
            CAPTURE(id);
            const float scale = scaleOf(id);
            CHECK(scale > 0.9f);
            CHECK(scale < 2.f);
            const float wild = f.registry.get<SpriteAssetComponent>(f.spawn("pokemon/" + id))->renderScale;
            CHECK(wild == f.registry.get<SpriteAssetComponent>(f.spawn("forms/" + id))->renderScale);
            const float width = f.registry.get<CollisionComponent>(f.spawn("forms/" + id))->width;
            CHECK(width < 0.75f * tile); // a path is a tile wide
            if (species.height >= 1.f) // Ponyta's folder has a bird's shadow (D222)
                CHECK(width > squirtleWidth);

            if (species.evolution && id != "dragonair") // 4 m long, and Dragonite is 2.2 m tall
                CHECK(f.assets.find<Species>(species.evolution->into)->height > species.height);
        });
        CHECK(f.assets.find<Species>("onix")->height == doctest::Approx(8.8f));
        CHECK(scaleOf("squirtle") < scaleOf("wartortle")); // drawn nearly as large as each other
        CHECK(scaleOf("wartortle") < scaleOf("blastoise"));
        CHECK(scaleOf("dragonair") == doctest::Approx(1.91f)); // the nearest to the limit
    }

    // An animation that copies another plays that one's sheets (import_pokemon.py).
    TEST_CASE("Dragonair stands with its walk, and Zubat hovers with its Shoot")
    {
        const Fixture f;
        const AnimationSet *dragonair = f.assets.find<AnimationSet>("dragonair");
        REQUIRE(dragonair != nullptr);
        CHECK(dragonair->clips.at("idle").imagePath == dragonair->clips.at("walk").imagePath);
        const AnimationSet *zubat = f.assets.find<AnimationSet>("zubat");
        REQUIRE(zubat != nullptr);
        REQUIRE(zubat->clips.contains("hover"));
        CHECK(zubat->clips.at("hover").imagePath.ends_with("/zubat/Shoot-Anim.png"));
        CHECK(zubat->clips.at("hover").loop);
    }

    // MovementAnimationSystem plays these by name; without one the picture freezes.
    TEST_CASE("the sets of things that move have the clips movement plays")
    {
        const Fixture f;
        for (const char *id : {"squirtle", "bulbasaur"})
        {
            CAPTURE(id);
            const AnimationSet *set = f.assets.find<AnimationSet>(id);
            REQUIRE(set != nullptr);
            CHECK(set->clips.contains("idle"));
            CHECK(set->clips.contains("walk"));
        }
        CHECK(f.assets.find<AnimationSet>("squirtle")->clips.contains("run")); // the player runs while sprinting
    }

    // MovementAnimationSystem drives "jump" by the arc (H05); z draws the height, so the rise drawn into Hop is
    // cancelled frame by frame (D81).
    TEST_CASE("every form's set has a jump clip with one frame offset per frame, cancelling the drawn rise")
    {
        Fixture f;
        REQUIRE(f.content.forms.size() >= 10);
        for (const auto &[id, components] : f.content.forms)
        {
            CAPTURE(id);
            const EntityID form = f.spawn("forms/" + id);
            const auto *animation = f.registry.get<AnimationComponent>(form);
            REQUIRE(animation != nullptr);
            const auto *sprite = f.registry.get<SpriteAssetComponent>(form);
            const std::string setId = !animation->clipSet.empty() ? animation->clipSet : (sprite ? sprite->assetId : "");
            const AnimationSet *set = f.assets.find<AnimationSet>(setId);
            REQUIRE(set != nullptr);
            const auto jump = set->clips.find("jump");
            REQUIRE(jump != set->clips.end());
            const AnimationSet::Clip &clip = jump->second;
            CHECK_FALSE(clip.loop);
            CHECK(clip.frameCount() >= 2); // frames in the air, and the landing
            REQUIRE(clip.frameOffsets.size() == static_cast<std::size_t>(clip.frameCount()));
            CHECK(clip.frameOffsets.front() == Vec2f{}); // frame 0 stands where the clip's offset puts it
            for (const Vec2f &offset : clip.frameOffsets)
            {
                CHECK(offset.x == 0.f);
                CHECK(offset.y >= 0.f); // a rise is moved back down
            }
            // It lands where it took off: Spearow's art lands 1 px high and Geodude's 3, which the offset moves back down.
            CHECK(clip.frameOffsets.back().x == 0.f);
            CHECK(clip.frameOffsets.back().y <= 3.f);
        }
    }

    TEST_CASE("every Pokemon's box has a height, the wild one's and its form's the same, and Tackle reaches it on the ground")
    {
        Fixture f;
        const float reach = 0.25f * GameConfig{}.tileSize;
        std::size_t pokemon = 0;
        for (const engine::AssetFile &file : engine::findAssetFiles(
                 std::filesystem::path(GAME_ASSETS_DIR) / "prefabs" / "pokemon", ".prefab.json"))
        {
            CAPTURE(file.id);
            const auto *wild = f.registry.get<CollisionComponent>(f.spawn("pokemon/" + file.id));
            REQUIRE(wild != nullptr);
            CHECK(std::isfinite(wild->sizeZ));
            CHECK(wild->offsetZ == 0.f); // from its feet
            CHECK(wild->sizeZ > reach);
            const float height = wild->sizeZ;
            CHECK(f.registry.get<CollisionComponent>(f.spawn("forms/" + file.id))->sizeZ == height);
            ++pokemon;
        }
        CHECK(pokemon == f.content.forms.size());
        const auto *player = f.registry.get<CollisionComponent>(f.spawn(f.manifest.player));
        CHECK(std::isfinite(player->sizeZ)); // through its form
    }

    // D82: a top between jump.low and jump.height could be crossed or not depending on the timing of the jump.
    // Not the movers': nobody stands on one, and one that is landed on is walked out of.
    TEST_CASE("every solid top of every prop and placement is at most jump.low or at least jump.height")
    {
        Fixture f;
        const float tile = GameConfig{}.tileSize;
        const float low = f.manifest.jump.low * tile;
        const float high = f.manifest.jump.height * tile;
        std::vector<std::string> withTops;
        auto check = [&](const std::string &name, EntityID id)
        {
            const std::optional<float> top = topOf(f.registry, id);
            if (!top || f.registry.has<ElevationComponent>(id))
                return;
            withTops.push_back(name);
            CHECK_MESSAGE((*top <= low || *top >= high),
                          name << ": its top is " << *top << " world px, between jump.low (" << low
                               << ") and jump.height (" << high << ")");
        };
        for (const engine::AssetFile &file : engine::findAssetFiles(std::filesystem::path(GAME_ASSETS_DIR) / "prefabs",
                                                                    ".prefab.json"))
        {
            if (file.id.starts_with("forms/"))
                continue; // a Pokemon's look: a mover only as part of one
            const auto entity = f.content.prefabs.spawn(f.registry, file.id, kPosition);
            if (entity.ok()) // a template can't be spawned alone
                check(file.id, entity.value());
        }
        for (const std::string &sceneId : f.sceneIds())
            for (const Scene::Entity &entity : f.scene(sceneId).entities)
                check(sceneId + "/" + entity.id,
                      f.content.prefabs.spawn(f.registry, entity.components, entity.position));

        // The low fence and the four low rocks, and the low fence where route_1 places it.
        const std::vector<std::string> expected{"props/rock_02", "props/rock_03", "props/rock_04", "props/rock_05",
                                                "props/wooden_fence_low"};
        for (const std::string &id : expected)
            CHECK(std::ranges::find(withTops, id) != withTops.end());
        CHECK(std::ranges::find(withTops, "route_1/wooden_fence_low_1") != withTops.end());
    }

    TEST_CASE("the low fence is lower than the old ones, with its art made by make_low_fence.py")
    {
        Fixture f;
        const EntityID low = f.spawn("props/wooden_fence_low");
        const EntityID old = f.spawn("props/wooden_fence_horizontal");
        REQUIRE(topOf(f.registry, low).has_value());
        CHECK(*topOf(f.registry, low) == 26.f); // 52 px of the sheet at 256 px a tile
        CHECK(*topOf(f.registry, low) <= f.manifest.jump.low * GameConfig{}.tileSize);
        CHECK_FALSE(topOf(f.registry, old).has_value()); // the old fences block at any height
        f.checkCollider(low, *f.registry.get<CollisionComponent>(old)); // the same footprint

        const Sheet *sheet = f.assets.find<Sheet>("wooden_fence_low");
        REQUIRE(sheet != nullptr);
        CHECK(sheet->frames.at("wooden_fence_low") == IntRect{{0, 0}, {220, 56}});
        CHECK(sheet->frames.at("wooden_fence_low").size.y < f.assets.find<Sheet>("summer_objects")->frames.at(
                                                                "wooden_fence_horizontal").size.y);
        CHECK(sheet->imagePath.ends_with("/textures/props/wooden_fence_low.png"));
        CHECK(std::filesystem::exists(sheet->imagePath));
    }

    TEST_CASE("the player jumps over the low fence and the low rocks - walking, it can't, nor jump the old fence or rock_01")
    {
        const Fixture f;
        for (const char *obstacle : {"props/wooden_fence_low", "props/rock_02", "props/rock_03", "props/rock_04",
                                     "props/rock_05"})
        {
            CAPTURE(obstacle);
            CHECK_FALSE(crosses(f, obstacle, false));
            CHECK(crosses(f, obstacle, true));
        }
        for (const char *obstacle : {"props/wooden_fence_horizontal", "props/rock_01"})
        {
            CAPTURE(obstacle);
            CHECK_FALSE(crosses(f, obstacle, true));
        }
    }

    TEST_CASE("the fox stands still and is animated without a direction")
    {
        Fixture f;
        const EntityID fox = f.spawn("characters/fox");
        CHECK_FALSE(f.registry.has<DirectionComponent>(fox));
        CHECK_FALSE(f.registry.has<VelocityComponent>(fox));
        CHECK(f.registry.has<NpcComponent>(fox)); // a character, not a prop (D148)
        AnimationSystem system(f.assets);
        system.update(f.registry, 0.15f); // a frame lasts 0.1 s
        CHECK(f.registry.get<AnimationComponent>(fox)->currentFrame == 1);
    }

    TEST_CASE("a tree blocks at its trunk, and a bush doesn't block")
    {
        Fixture f;
        const EntityID tree = f.spawn("props/tree_medium");
        f.checkCollider(tree, {-5.f, -20.f, 40.f, 25.f});
        CHECK(f.depth(tree) == 260.f); // 40 image pixels above its position, at half size

        const EntityID bush = f.spawn("props/bushes_large");
        CHECK_FALSE(f.registry.has<CollisionComponent>(bush));
        CHECK(f.depth(bush) == 267.5f);
    }

    TEST_CASE("the pickup is a template that needs an item and doesn't block")
    {
        Fixture f;
        CHECK_FALSE(f.content.prefabs.spawn(f.registry, "items/pickup", kPosition).ok());

        const EntityID pickup =
            f.place("items/pickup",
                    R"({"sprite": {"sheet": "summer_objects", "frame": "campfire"}, "worldItem": {"item": "potion"}})");
        const auto &item = *f.registry.get<WorldItemComponent>(pickup);
        CHECK(item.itemId == "potion");
        CHECK(item.quantity == 1);
        f.checkCollider(pickup, {0.f, 0.f, 64.f, 64.f, false}); // solid, the player could never touch it

        const auto missing = f.content.prefabs.compile("items/pickup", nlohmann::json::object(), "entities[0]");
        REQUIRE_FALSE(missing.ok());
        REQUIRE(missing.error().size() == 1);
        CHECK(missing.error().front() == "entities[0].components.worldItem.item: required key is missing");
    }

    TEST_CASE("every species drops a potion in a quarter of the cases, a team's members coins, one a level, in half (D187)")
    {
        const Fixture f;
        f.assets.repository<Species>().forEach([&](const std::string &id, const Species &species)
        {
            CAPTURE(id);
            REQUIRE(species.drops.size() == 1);
            CHECK(species.drops[0].item == "potion");
            CHECK(species.drops[0].quantity == 1);
            CHECK(species.drops[0].chance == 0.25f);
        });
        CHECK(f.manifest.teamDrops.item == "coin");
        CHECK(f.manifest.teamDrops.perLevel == 1);
        CHECK(f.manifest.teamDrops.chance == 0.5f);
    }

    TEST_CASE("every item can lie on the ground: prefabs/items/<id> with its frame of sheets/items, made by make_items.py")
    {
        Fixture f;
        const Sheet *sheet = f.assets.find<Sheet>("items");
        REQUIRE(sheet != nullptr);
        CHECK(std::filesystem::exists(sheet->imagePath));
        f.assets.repository<ItemMetadata>().forEach([&](const std::string &id, const ItemMetadata &)
        {
            CAPTURE(id);
            CHECK(sheet->frames.contains(id));
            const EntityID item = f.spawn("items/" + id);
            CHECK(f.registry.get<WorldItemComponent>(item)->itemId == id);
            CHECK(f.registry.has<SpriteAssetComponent>(item));
            f.checkCollider(item, {0.f, 0.f, 64.f, 64.f, false});
        });
    }

    TEST_CASE("route_1 and viridian_forest lead to each other, and the player arrives next to a warp, not on it")
    {
        Fixture f;
        struct Warp
        {
            std::string scene;
            std::string spawn;
            AABB box;
        };
        const auto warpsOf = [&f](const std::string &id)
        {
            Registry world;
            SceneSpawner::spawnEntities(f.scene(id), world, f.content.prefabs);
            std::vector<Warp> warps;
            world.each<WarpComponent>([&](EntityID e, const WarpComponent &warp)
            {
                const auto box = Boxes::boxOf(world, e);
                REQUIRE(box.has_value());
                warps.push_back({warp.sceneId, warp.spawn, *box});
            });
            return warps;
        };
        const auto playerBoxAt = [&f](const std::string &scene, const std::string &spawn)
        {
            const SpawnPoint at = f.scene(scene).spawns.at(spawn);
            const EntityID player = f.content.prefabs.spawn(f.registry, f.content.player, Vec2f{at.x, at.y});
            const auto box = Boxes::boxOf(f.registry, player);
            REQUIRE(box.has_value());
            return *box;
        };

        const auto route = warpsOf("route_1");
        const auto forest = warpsOf("viridian_forest");
        REQUIRE(route.size() == 2); // the second leads to countryside/route_1
        REQUIRE(forest.size() == 1);
        CHECK(route[0].scene == "viridian_forest");
        CHECK(route[0].spawn == "from_route_1");
        CHECK(forest[0].scene == "route_1");
        CHECK(forest[0].spawn == "from_viridian_forest");

        CHECK_FALSE(playerBoxAt("viridian_forest", "from_route_1").intersects(forest[0].box));
        CHECK_FALSE(playerBoxAt("route_1", "from_viridian_forest").intersects(route[0].box));
        CHECK_FALSE(playerBoxAt("route_1", "default").intersects(route[0].box)); // the start
    }

    TEST_CASE("in every scene the player can walk from the default spawn to every other spawn and every warp")
    {
        const Fixture f;
        for (const std::string &sceneId : f.sceneIds())
        {
            CAPTURE(sceneId);
            const Standing standing{f, sceneId};
            std::vector<AABB> goals;
            for (const EntityID id : standing.world.collect<WarpComponent>())
                goals.push_back(*Boxes::boxOf(standing.world, id));
            for (const auto &[name, spawn] : standing.scene.spawns)
            {
                CAPTURE(name);
                const AABB at = standing.playerAt(spawn.x, spawn.y);
                CHECK(standing.isFree(at));
                goals.push_back(at);
            }
            const std::vector<bool> reached = standing.reached(goals);
            for (std::size_t i = 0; i < goals.size(); ++i)
                CHECK_MESSAGE(reached[i], "can't reach what is at (" << goals[i].x << ", " << goals[i].y << ")");
        }
    }

    // wild_pokemon WP07: any of the team may lead. Some don't fit exactly where one arrives (an Onix in route_1).
    TEST_CASE("every Pokemon has room where it arrives in a scene, or a few pixels beside it")
    {
        const Fixture f;
        const float tile = GameConfig{}.tileSize;
        CHECK(f.content.forms.size() >= 70);
        for (const std::string &sceneId : f.sceneIds())
        {
            CAPTURE(sceneId);
            const Standing standing{f, sceneId};
            Registry still; // without those who wander: they are elsewhere by then
            for (const AABB &solid : standing.solids)
            {
                const EntityID id = still.create();
                still.add<PositionComponent>(id, solid.x + solid.width / 2.f, solid.y + solid.height);
                still.add<CollisionComponent>(id, 0.f, 0.f, solid.width, solid.height);
            }
            SpatialIndex index;
            SessionSpatial::rebuild(index, still, standing.scene.map);
            const SessionNavigation navigation{standing.scene.map, still, index};
            for (const auto &[species, form] : f.content.forms)
            {
                CAPTURE(species);
                const CollisionComponent box = boxOfForm(f, species);
                for (const auto &[name, spawn] : standing.scene.spawns)
                {
                    CAPTURE(name);
                    CHECK(FreeSpot::nearest(navigation, box, Vec2f{spawn.x, spawn.y}, EntityID{}, Traversal::Walking,
                                            tile / 4.f)
                              .has_value());
                }
            }
        }
    }

    // wild_pokemon WP06: the stairs of the platforms were 0.4 tiles wide, too narrow from about a Lairon up.
    TEST_CASE("in every scenery the widest Pokemon can walk to every spawn, warp, item and wild Pokemon")
    {
        const Fixture f;
        const std::string widest = widestSpecies(f);
        CAPTURE(widest);
        CHECK(boxOfForm(f, widest).width > boxOfForm(f, "blastoise").width);
        int items = 0;
        for (const std::string &sceneId : f.sceneIds())
        {
            if (sceneId.find('/') == std::string::npos)
                continue; // not a scenery
            CAPTURE(sceneId);
            const Standing standing{f, sceneId, widest};
            std::vector<AABB> goals;
            for (const auto &[name, spawn] : standing.scene.spawns)
            {
                CAPTURE(name);
                const AABB at = standing.playerAt(spawn.x, spawn.y);
                CHECK(standing.isFree(at));
                goals.push_back(at);
            }
            const auto add = [&](EntityID id) { goals.push_back(*Boxes::boxOf(standing.world, id)); };
            std::ranges::for_each(standing.world.collect<WarpComponent>(), add);
            const auto lying = standing.world.collect<WorldItemComponent>();
            items += static_cast<int>(lying.size());
            std::ranges::for_each(lying, add);
            for (const EntityID id : standing.world.collect<WildComponent>())
                if (kindOf(standing.world.get<LocomotionComponent>(id)->mode) != LocomotionKind::Flying)
                    add(id);
            const std::vector<bool> reached = standing.reached(goals);
            for (std::size_t i = 0; i < goals.size(); ++i)
                CHECK_MESSAGE(reached[i], "can't reach what is at (" << goals[i].x << ", " << goals[i].y << ")");
        }
        CHECK(items > 0);
    }

    // SN03: the cliff's tiles blocked as a whole, also the grass on the platform above the drawn cliff.
    TEST_CASE("a platform blocks where its edge is drawn, and not on the grass beside it")
    {
        const Fixture f;
        const Standing standing{f, "swamp/route_1"};
        const float tile = GameConfig{}.tileSize;
        const auto isFree = [&](float x, float y) { return standing.isFree(standing.playerAt(x * tile, y * tile)); };
        // The west platform is 7 x 4 tiles from (2, 3), its stairs in the middle of its fourth column.
        CHECK(isFree(6.5f, 6.6f));        // on it, above the cliff
        CHECK_FALSE(isFree(6.5f, 6.9f));  // the cliff
        CHECK(isFree(6.5f, 7.2f));        // below it
        CHECK(isFree(5.5f, 6.9f));        // the stairs
        CHECK_FALSE(isFree(6.f, 3.3f));   // its upper edge
        CHECK(isFree(2.1f, 3.3f));        // outside the round corner

        // The stairs are open for 0.75 tiles, wide enough for every Pokemon, but not for one that stands beside them.
        for (const std::string &species : {std::string("blastoise"), widestSpecies(f)})
        {
            CAPTURE(species);
            const Standing large{f, "swamp/route_1", species};
            const float feet = -large.box.offsetY / tile;
            for (const float y : {6.5f, 6.75f, 7.f, 7.25f})
                CHECK(large.isFree(large.playerAt(5.5f * tile, (y + feet) * tile)));
            CHECK_FALSE(large.isFree(large.playerAt(5.8f * tile, (6.9f + feet) * tile)));
        }
    }

    TEST_CASE("no warp of any scene leads onto another warp")
    {
        Fixture f;
        const EntityID player = f.content.prefabs.spawn(f.registry, f.content.player, Vec2f{0.f, 0.f});
        const CollisionComponent box = *f.registry.get<CollisionComponent>(player);
        std::map<std::string, Registry> worlds;
        for (const std::string &sceneId : f.sceneIds())
            SceneSpawner::spawnEntities(f.scene(sceneId), worlds[sceneId], f.content.prefabs);
        for (auto &[sceneId, world] : worlds)
            world.each<WarpComponent>([&](EntityID, const WarpComponent &warp)
            {
                CAPTURE(sceneId);
                CAPTURE(warp.sceneId);
                const SpawnPoint at = f.scene(warp.sceneId).spawns.at(warp.spawn);
                const Registry &target = worlds.at(warp.sceneId);
                for (const EntityID other : target.collect<WarpComponent>())
                    CHECK_FALSE(Boxes::boxOf(target, other)->intersects(box.resolve(at.x, at.y)));
            });
    }

    // Written by make_sceneries.py from the scenery's exits (D206); this is what the player reads.
    TEST_CASE("the signposts of every scenery say where one is and what lies which way, and fit in the box")
    {
        Fixture f;
        FileSystemAssetResolver resolver(GAME_ASSETS_DIR);
        ResourceCache cache(resolver);
        const FontHandle font = cache.font(f.manifest.uiFont.generic_string());
        REQUIRE_FALSE(cache.isPlaceholder(font));
        const auto measure = [&](const std::string &text) { return cache.textWidth(font, text, 24); };

        for (const std::string &sceneId : f.sceneIds())
        {
            if (sceneId.find('/') == std::string::npos)
                continue; // not a scenery
            CAPTURE(sceneId);
            const Scene &scene = f.scene(sceneId);
            Registry world;
            SceneSpawner::spawnEntities(scene, world, f.content.prefabs);

            int signs = 0;
            world.each<InteractableComponent>([&](EntityID, const InteractableComponent &interactable)
            {
                if (interactable.name != "Signpost")
                    return;
                ++signs;
                REQUIRE(interactable.options.size() == 1);
                CHECK(interactable.options[0].interactionId == "signs/" + sceneId);
            });
            CHECK(signs > 0);

            const auto *sign = f.assets.find<InteractionAssetMetadata>("signs/" + sceneId);
            REQUIRE(sign != nullptr);
            CHECK(sign->repeatable);
            std::string said;
            for (const auto &step : sign->steps)
            {
                const auto *page = dynamic_cast<const DialogueStep *>(step.get());
                REQUIRE(page != nullptr);
                CHECK(page->text.starts_with(scene.name + "\n"));
                const std::vector<std::string> lines = TextWrap::lines(page->text, 576.f, measure);
                CHECK(lines.size() <= 4); // DialogueState's box
                CHECK(std::ranges::count(page->text, '\n') + 1 == static_cast<std::ptrdiff_t>(lines.size()));
                said += page->text + "\n";
            }

            const float width = scene.map.getWidth() * scene.map.getTileSize();
            const float height = scene.map.getHeight() * scene.map.getTileSize();
            for (const EntityID id : world.collect<WarpComponent>())
            {
                const AABB box = *Boxes::boxOf(world, id);
                const float x = box.x + box.width / 2.f;
                const float y = box.y + box.height / 2.f;
                const std::vector<std::pair<float, std::string>> edges{
                    {y, "North"}, {width - x, "East"}, {height - y, "South"}, {x, "West"}};
                const std::string way = std::ranges::min_element(edges)->second + ": " +
                                        f.scene(world.get<WarpComponent>(id)->sceneId).name + "\n";
                CAPTURE(way);
                CHECK(said.find(way) != std::string::npos);
            }
        }
    }

    // A creature placed inside a solid prop can never walk out of it (found with the forest Charmander in E01).
    TEST_CASE("no wild Pokemon starts inside another solid collider, or in water, lava or rock")
    {
        const Fixture f;
        int wilds = 0;
        for (const std::string &sceneId : f.sceneIds())
        {
            CAPTURE(sceneId);
            Registry world;
            SceneSpawner::spawnEntities(f.scene(sceneId), world, f.content.prefabs);
            const auto solids = world.collect<CollisionComponent>();
            const Map &map = f.scene(sceneId).map;
            for (const EntityID wild : world.collect<WildComponent>())
            {
                ++wilds;
                const auto box = Boxes::boxOf(world, wild);
                REQUIRE(box.has_value());
                CHECK(map.inBounds(*box));
                if (kindOf(world.get<LocomotionComponent>(wild)->mode) != LocomotionKind::Flying)
                    CHECK(map.isWalkable(*box)); // not in water, lava or rock
                for (const EntityID other : solids)
                {
                    if (other == wild || !world.get<CollisionComponent>(other)->solid)
                        continue;
                    const auto otherBox = Boxes::boxOf(world, other);
                    REQUIRE(otherBox.has_value());
                    CAPTURE(other.index);
                    CHECK_FALSE(box->intersects(*otherBox));
                }
            }
        }
        CHECK(wilds > 0);
    }

    // E10: the wild Pokemon of a scene, as placed: id, species, level range.
    TEST_CASE("each map has a wild Bulbasaur and a wild Charmander, the starters the player isn't, and viridian_forest its flock")
    {
        const Fixture f;
        using Wild = std::tuple<std::string, std::string, int, int>;
        const std::vector<std::pair<std::string, std::vector<Wild>>> expected{
            {"route_1", {{"bulbasaur_1", "bulbasaur", 3, 5}, {"charmander_2", "charmander", 3, 4}}},
            {"viridian_forest",
             {{"charmander_1", "charmander", 3, 5},
              {"bulbasaur_2", "bulbasaur", 3, 4},
              {"spearow_1", "spearow", 2, 4}, // the flock's: D133
              {"spearow_2", "spearow", 2, 4},
              {"spearow_3", "spearow", 2, 4},
              {"spearow_4", "spearow", 2, 4},
              {"fearow_1", "fearow", 6, 7}}}};
        for (const auto &[sceneId, wilds] : expected)
        {
            CAPTURE(sceneId);
            std::vector<Wild> found;
            for (const Scene::Entity &entity : f.scene(sceneId).entities)
            {
                const auto *creature = entity.components.find<CreatureDef>();
                if (entity.components.find<WildDef>() && creature)
                    found.emplace_back(entity.id, creature->species, creature->level.min, creature->level.max);
            }
            CHECK(found == wilds);
        }
    }

    // wild_pokemon D210, D211: who lives where, as in docs/20_wild_pokemon/POKEMON.md section 2. The blueprints of the
    // maps have the same tables, and make_sceneries.py checks them.
    TEST_CASE("seven Pokemon live in each biome: three in all its maps, two in two, two in one, of which one at one spot")
    {
        struct Resident
        {
            std::string species;
            int low, high; // levels
            std::vector<std::string> maps;
        };
        const std::vector<std::string> all{"route_1", "route_2", "village"};
        const std::vector<std::string> routes{"route_1", "route_2"};
        const std::vector<std::string> later{"route_2", "village"};
        // Of each biome: three common, two uncommon, the rare one and the ultra rare one.
        const std::vector<std::pair<std::string, std::vector<Resident>>> biomes{
            {"countryside",
             {{"sentret", 3, 6, all}, {"oddish", 3, 6, all}, {"starly", 3, 5, all}, {"mareep", 4, 6, later},
              {"ponyta", 4, 6, routes}, {"scyther", 7, 8, {"route_2"}}, {"snorlax", 10, 10, {"route_1"}}}},
            {"swamp",
             {{"wooper", 5, 8, all}, {"lotad", 5, 8, all}, {"croagunk", 6, 9, all}, {"muk", 8, 9, later},
              {"politoed", 7, 9, {"route_1", "village"}}, {"toxicroak", 9, 10, {"route_1"}}, {"goodra", 13, 13, {"route_2"}}}},
            {"frozen",
             {{"swinub", 6, 9, all}, {"snorunt", 6, 9, all}, {"spheal", 6, 9, all}, {"lapras", 8, 10, routes},
              {"sneasel", 7, 9, later}, {"dratini", 10, 11, {"route_2"}}, {"mamoswine", 14, 14, {"route_1"}}}},
            {"cave",
             {{"zubat", 7, 9, all}, {"geodude", 7, 10, all}, {"aron", 7, 10, all}, {"graveler", 9, 11, routes},
              {"lairon", 9, 11, later}, {"aggron", 12, 13, {"route_2"}}, {"onix", 14, 14, {"route_1"}}}},
            {"volcano",
             {{"slugma", 9, 12, all}, {"numel", 9, 12, all}, {"houndour", 9, 11, all}, {"magmar", 11, 13, routes},
              {"houndoom", 11, 13, later}, {"camerupt", 12, 14, {"route_1"}}, {"charizard", 16, 16, {"route_2"}}}}};

        const Fixture f;
        for (const auto &[biome, residents] : biomes)
        {
            CAPTURE(biome);
            REQUIRE(residents.size() == 7);
            std::map<std::string, std::vector<std::string>> homes; // species -> its maps, one for each placement
            for (const std::string &map : all)
            {
                CAPTURE(map);
                int wilds = 0;
                for (const Scene::Entity &entity : f.scene(biome + "/" + map).entities)
                {
                    const auto *creature = entity.components.find<CreatureDef>();
                    if (!entity.components.find<WildDef>() || !creature)
                        continue;
                    ++wilds;
                    CAPTURE(creature->species);
                    homes[creature->species].push_back(map);
                    const auto resident = std::ranges::find(residents, creature->species, &Resident::species);
                    REQUIRE(resident != residents.end());
                    CHECK(creature->level.min >= resident->low);
                    CHECK(creature->level.max <= resident->high);

                    // Who has a hovering clip flies, and lands now and then.
                    const auto *locomotion = entity.components.find<LocomotionDef>();
                    const bool flies = creature->species == "starly" || creature->species == "zubat";
                    CHECK((locomotion && locomotion->mode == LocomotionKind::Flying) == flies);
                    // The ultra rare one stays at its spot.
                    if (resident == residents.end() - 1)
                        CHECK(entity.components.find<WanderDef>()->allowedTiles.size() == 9);
                }
                CHECK(wilds >= 4);
                CHECK(wilds <= 9);
            }
            CHECK(homes.size() == residents.size());
            for (const Resident &resident : residents)
            {
                CAPTURE(resident.species);
                std::vector<std::string> maps = homes[resident.species];
                if (&resident == &residents.back())
                    CHECK(maps.size() == 1); // one Pokemon
                maps.erase(std::unique(maps.begin(), maps.end()), maps.end());
                CHECK(maps == resident.maps);
            }
        }
    }

    // E10: from a fresh start the first evolution takes a handful of wins: at
    // their lowest levels the four wild starters of one round trip are enough,
    // and no two are, even at their highest. The flock of viridian_forest (M07d)
    // comes on top: a Fearow, the strongest wild Pokemon, is enough alone.
    TEST_CASE("the wins over the wild starters of one round trip take the starting Squirtle to its first evolution")
    {
        const Fixture f;
        const Species &squirtle = *f.assets.find<Species>("squirtle");
        REQUIRE(squirtle.evolution.has_value());
        const int needed = Experience::at(squirtle.growth, squirtle.evolution->level) - Experience::at(squirtle.growth, 5);
        CHECK(needed == 101);

        std::vector<std::pair<int, int>> yields; // lowest, highest level
        for (const char *sceneId : {"route_1", "viridian_forest"})
            for (const Scene::Entity &entity : f.scene(sceneId).entities)
            {
                const auto *creature = entity.components.find<CreatureDef>();
                if (!entity.components.find<WildDef>() || !creature)
                    continue;
                if (creature->species == "fearow")
                    CHECK(Experience::yield(f.assets.find<Species>("fearow")->baseExp, creature->level.min) >= needed);
                if (creature->species != "bulbasaur" && creature->species != "charmander")
                    continue;
                const int baseExp = f.assets.find<Species>(creature->species)->baseExp;
                const auto scaled = [&](int level)
                {
                    return std::max(1, static_cast<int>(static_cast<float>(Experience::yield(baseExp, level)) *
                                                        f.manifest.experience.scale));
                };
                yields.emplace_back(scaled(creature->level.min), scaled(creature->level.max));
            }
        REQUIRE(yields.size() == 4);
        int lowest = 0;
        std::vector<int> highest;
        for (const auto &[low, high] : yields)
        {
            lowest += low;
            highest.push_back(high);
        }
        std::ranges::sort(highest, std::greater<>{});
        CHECK(lowest >= needed);
        CHECK(highest[0] + highest[1] < needed);
    }

    TEST_CASE("the warp prefab is a template that needs a scene and doesn't block")
    {
        Fixture f;
        CHECK_FALSE(f.content.prefabs.spawn(f.registry, "triggers/warp", kPosition).ok());
        const EntityID warp = f.place("triggers/warp", R"({"warp": {"scene": "route_1"}})");
        CHECK(f.registry.get<WarpComponent>(warp)->spawn == "default");
        f.checkCollider(warp, {0.f, 0.f, 128.f, 128.f, false});
    }

    TEST_CASE("the fox in viridian_forest gives 10 Pokeballs once, to who comes near or asks, and trades as often as one likes")
    {
        const Fixture f;
        Registry world;
        SceneSpawner::spawnEntities(f.scene("viridian_forest"), world, f.content.prefabs);
        int found = 0;
        world.each<InteractableComponent>([&](EntityID, const InteractableComponent &interactable)
        {
            if (interactable.targetKey != "viridian_forest/trader_fox")
                return;
            ++found;
            REQUIRE(interactable.options.size() == 3);
            CHECK(interactable.options[0].trigger == InteractableComponent::Trigger::Proximity);
            CHECK(interactable.options[0].interactionId == "gifts/first_pokeballs");
            CHECK(interactable.options[1].trigger == InteractableComponent::Trigger::Press);
            CHECK(interactable.options[1].interactionId == "gifts/first_pokeballs"); // the same, so once in all
            CHECK(interactable.options[2].trigger == InteractableComponent::Trigger::Press);
            CHECK(interactable.options[2].interactionId == "trades/potion_for_pokeball");
        });
        CHECK(found == 1);

        const auto *gift = f.assets.find<InteractionAssetMetadata>("gifts/first_pokeballs");
        REQUIRE(gift != nullptr);
        CHECK_FALSE(gift->repeatable);
        int balls = 0;
        for (const auto &step : gift->steps)
            if (const auto *grant = dynamic_cast<const GrantItemStep *>(step.get()))
            {
                CHECK(grant->itemId == f.manifest.capture.item);
                balls += grant->quantity;
            }
        CHECK(balls == 10); // D226
        CHECK(f.manifest.capture.flash == 0.5f); // D228

        const auto *trade = f.assets.find<InteractionAssetMetadata>("trades/potion_for_pokeball");
        REQUIRE(trade != nullptr);
        CHECK(trade->repeatable);
        REQUIRE(trade->steps.size() == 1);
        CHECK(trade->steps[0]->type == "choice");
    }

    TEST_CASE("the opponents' list has room for every species' name at any level")
    {
        Fixture f;
        FileSystemAssetResolver resolver(GAME_ASSETS_DIR);
        ResourceCache cache(resolver);
        const FontHandle font = cache.font(f.manifest.uiFont.generic_string());
        REQUIRE_FALSE(cache.isPlaceholder(font));
        const OpponentListConfig &list = f.manifest.opponentList;
        // From the bar's left edge to the edge of the screen.
        const float room = list.barWidth + 2.f * f.manifest.playerHud.border + list.marginX;
        f.assets.repository<Species>().forEach([&](const std::string &id, const Species &species)
        {
            CAPTURE(id);
            const std::string label = PlayerHudRenderer::label(species.name, Experience::kMaxLevel);
            CHECK(cache.textWidth(font, label, list.textSize) <= room);
        });
    }

    TEST_CASE("every Pokemon has a picture for the team's screen that stays in its row, and the longest line fits (WP11)")
    {
        Fixture f;
        CHECK(f.content.forms.size() >= 70);
        FileSystemAssetResolver resolver(GAME_ASSETS_DIR);
        ResourceCache cache(resolver);
        const FontHandle font = cache.font(f.manifest.uiFont.generic_string());
        // TeamState's line: 408 px wide, two lines of 18 px.
        const auto measure = [&](const std::string &text) { return cache.textWidth(font, text, 18); };
        for (const auto &[id, form] : f.content.forms)
        {
            CAPTURE(id);
            const auto picture = SpeciesPicture::of(f.content, f.assets, id, Vec2f{44.f, 58.f}, 54.f);
            REQUIRE(picture.has_value());
            CHECK(std::filesystem::exists(picture->texturePath));
            CHECK(picture->renderScale >= 0.8f);
            CHECK(picture->y - static_cast<float>(picture->textureRect.size.y) * picture->renderScale >= 3.9f);
            const std::string &name = f.assets.get(f.assets.handle<Species>(id)).name;
            CHECK(TextWrap::lines("Release " + name + "? It won't come back.", 408.f, measure).size() <= 2);
            CHECK(TextWrap::lines(name + " was released. Bye, " + name + "!", 408.f, measure).size() <= 2);
        }
    }

    TEST_CASE("the UI font measures text, and the longest evolution line wraps inside the dialogue box")
    {
        Fixture f;
        FileSystemAssetResolver resolver(GAME_ASSETS_DIR);
        ResourceCache cache(resolver);
        const FontHandle font = cache.font(f.manifest.uiFont.generic_string());
        REQUIRE_FALSE(cache.isPlaceholder(font));
        constexpr unsigned int kSize = 24; // UISystem's dialogue text
        CHECK(cache.textWidth(font, "Hello", kSize) > 0.f);
        CHECK(cache.textWidth(font, "Hello there", kSize) > cache.textWidth(font, "Hello", kSize));

        // DialogueState's box is 600 px wide, with 12 px of padding on each side.
        const std::string line = "Congratulations! Your Squirtle evolved into Wartortle!";
        const auto measure = [&](const std::string &text) { return cache.textWidth(font, text, kSize); };
        const std::vector<std::string> lines = TextWrap::lines(line, 576.f, measure);
        CHECK(lines.size() >= 2); // it didn't fit on one line before E09's fix
        CHECK(lines.size() <= 4); // the box has room for four
        for (const std::string &wrapped : lines)
        {
            CAPTURE(wrapped);
            CHECK(measure(wrapped) <= 576.f);
        }
    }
}

} // namespace pokemon_rpg
