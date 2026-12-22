// Tests for SessionContent (pokemon_rpg/session/SessionContent.h): the prefabs, scenes
// and player that game.json names, and the errors that stop the start, one
// stage at a time. Broken content is written to a temp folder and checked
// against the assets of fixtures/session/ (TestSession.h).
#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include "TempFolder.h"
#include "TestSession.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/utility/EngineExceptions.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"

namespace pokemon_rpg
{
using engine::AssetLoadException;
using engine::CollisionComponent;
using engine::ComponentDefs;
using engine::EntityID;
using engine::JsonMetadataSource;
using engine::PrefabLibrary;
using engine::Registry;
using engine::TempFolder;

namespace
{
    constexpr const char *kScene = R"({"name": "S", "size": [1, 1], "spawns": {"default": [0, 0]}, "entities": [],
                                       "layers": [{"name": "ground", "tileset": "grass", "tiles": [[0]]}]})";

    constexpr const char *kTrainedBase = R"({"template": true, "components": {"movement": {"speed": 48}}})";

    // A player and the scene "start" with the leader of a Charmander and a
    // Bulbasaur. The members' template and their forms are left to the test.
    void writeTeam(const TempFolder &root)
    {
        root.write("prefabs/player.prefab.json", R"({"components": {}})");
        root.write("scenes/start.scene.json", R"({"name": "S", "size": [5, 2], "spawns": {"default": [0, 0]},
            "layers": [{"name": "ground", "tileset": "grass", "tiles": [[0, 0, 0, 0, 0], [0, 0, 0, 0, 0]]}],
            "areas": {"pond": {"at": [2, 0], "size": [3, 2]}},
            "entities": [
                {"prefab": "player", "at": [0, 0]},
                {"id": "leader", "prefab": "player", "at": [1, 1], "components": {
                    "collider": {"size": [0.5, 0.5], "unit": "tiles"}, "movement": {"speed": 60},
                    "creature": {"species": "bulbasaur"}, "interactable": {"interaction": "giftPotion"},
                    "team": {"field": "pond", "members": [
                        {"species": "charmander", "level": 6},
                        {"species": "bulbasaur", "level": 7, "moves": ["ember", "tackle"], "slotWeights": [90, 10]}]}}}
            ]})");
    }

    // The AssetLoadException message loading `root` throws, or "".
    std::string loadError(const TempFolder &root, const ContentManifest &manifest)
    {
        const TestSession f;
        try
        {
            (void)f.loadFrom(root.path(), manifest); // only the exception matters
        }
        catch (const AssetLoadException &e)
        {
            return e.what();
        }
        return "";
    }
}

TEST_SUITE("SessionContent")
{
    TEST_CASE("the prefabs, the scenes and the player are loaded from the asset root")
    {
        const TestSession f;
        CHECK(f.content.prefabs.size() == 5); // player, sign, warp, forms/larva, forms/moth
        CHECK(f.content.scenes.size() == 2);
        CHECK(f.content.scenes.find("start") != nullptr);
        const auto *movement = f.content.player.find<MovementDef>();
        REQUIRE(movement != nullptr);
        CHECK(movement->speed == 128.f);
    }

    TEST_CASE("a broken prefab stops the load before the scenes are checked")
    {
        TempFolder root("session_content_prefab");
        root.write("prefabs/player.prefab.json", R"({"components": {"health": {"max": 0}}})");
        root.write("scenes/start.scene.json", "{}");
        CHECK(loadError(root, {"start", "player", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}}) ==
              "Prefabs: 1 content error:\n  " + (root.path() / "prefabs/player.prefab.json").generic_string() +
                  ": components.health.max: must be >= 1");
    }

    TEST_CASE("broken scenes and an unknown player are listed together")
    {
        TempFolder root("session_content_scene");
        root.write("prefabs/tree.prefab.json", R"({"components": {}})");
        root.write("scenes/start.scene.json", "[]");
        CHECK(loadError(root, {"start", "player", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}}) ==
              "Scenes: 2 content errors:\n  " + (root.path() / "scenes/start.scene.json").generic_string() +
                  ": expected an object, got an array of 0" +
                  "\n  game.json: player.prefab: unknown prefab 'player'");
    }

    TEST_CASE("an unknown start scene and a template as the player are errors of game.json")
    {
        TempFolder root("session_content_manifest");
        root.write("prefabs/base.prefab.json", R"({"template": true, "components": {"creature": {}}})");
        root.write("scenes/start.scene.json", kScene);
        CHECK(loadError(root, {"strat", "base", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}}) ==
              "Scenes: 2 content errors:"
              "\n  game.json: startScene: unknown scene 'strat'"
              "\n  game.json: player.components.creature.species: required key is missing");
    }

    TEST_CASE("game.json's shadow must name a sheet that has its frame")
    {
        TempFolder root("session_content_shadow");
        root.write("prefabs/player.prefab.json", R"({"components": {}})");
        root.write("scenes/start.scene.json", kScene);
        ContentManifest manifest{"start", "player", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}};

        manifest.shadow = ShadowConfig{"fx", "shadow"}; // fixtures/session/sheets/fx.sheet.json
        CHECK(loadError(root, manifest).empty());

        manifest.shadow = ShadowConfig{"smoke", "shadow"};
        CHECK(loadError(root, manifest) == "Scenes: 1 content error:\n  game.json: shadow.sheet: unknown sheet 'smoke'");

        manifest.shadow = ShadowConfig{"fx", "puff"};
        CHECK(loadError(root, manifest) ==
              "Scenes: 1 content error:\n  game.json: shadow.frame: sheet 'fx' has no frame 'puff'");

        manifest.shadow = ShadowConfig{}; // none: nothing to check
        CHECK(loadError(root, manifest).empty());
    }

    TEST_CASE("a warp to a scene or spawn that doesn't exist is an error of the scene that places it")
    {
        TempFolder root("session_content_warp");
        root.write("prefabs/player.prefab.json", R"({"components": {}})");
        root.write("prefabs/warp.prefab.json", R"({"template": true, "components": {
            "collider": {"size": [1, 1], "unit": "tiles", "solid": false}, "warp": {}}})");
        root.write("scenes/start.scene.json", R"({"name": "S", "size": [1, 1], "spawns": {"default": [0, 0]},
            "layers": [{"name": "ground", "tileset": "grass", "tiles": [[0]]}],
            "entities": [
                {"prefab": "warp", "at": [0, 0], "components": {"warp": {"scene": "nowhere"}}},
                {"prefab": "warp", "at": [0, 0], "components": {"warp": {"scene": "start", "spawn": "nowhere"}}},
                {"prefab": "warp", "at": [0, 0], "components": {"warp": {"scene": "start"}}}
            ]})");
        const std::string file = (root.path() / "scenes/start.scene.json").generic_string();
        CHECK(loadError(root, {"start", "player", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}}) ==
              "Scenes: 2 content errors:\n  " + file + ": entities[0].components.warp.scene: unknown scene 'nowhere'" +
                  "\n  " + file + ": entities[1].components.warp.spawn: scene 'start' has no spawn 'nowhere'");
    }

    TEST_CASE("a species' form is kept by species id, and a species without a form prefab has none")
    {
        TempFolder root("session_content_forms");
        root.write("prefabs/player.prefab.json", R"({"components": {}})");
        root.write("prefabs/forms/bulbasaur.prefab.json", R"({"components": {"movement": {"speed": 32}}})");
        root.write("scenes/start.scene.json", kScene);
        const TestSession f;
        const SessionContent content = f.loadFrom(root.path(), {"start", "player", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
        REQUIRE(content.forms.size() == 1);
        const auto bulbasaur = content.forms.find("bulbasaur");
        REQUIRE(bulbasaur != content.forms.end());
        REQUIRE(bulbasaur->second.find<MovementDef>() != nullptr);
        CHECK(bulbasaur->second.find<MovementDef>()->speed == 32.f);
        CHECK_FALSE(content.forms.contains("charmander"));
    }

    TEST_CASE("a team's members are kept by the leader's target key - one spawned with its form is a whole Pokemon (D157)")
    {
        TempFolder root("session_content_team");
        writeTeam(root);
        root.write("prefabs/creatures/trained_base.prefab.json", kTrainedBase);
        for (const char *id : {"bulbasaur", "charmander"})
            root.write(std::string("prefabs/forms/") + id + ".prefab.json",
                       R"({"components": {"collider": {"size": [0.5, 0.25], "unit": "tiles"}}})");
        const TestSession f;
        CHECK(f.content.teams.empty());
        const SessionContent content = f.loadFrom(root.path(), {"start", "player", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}});
        REQUIRE(content.teams.size() == 1);
        REQUIRE(content.teams.contains("start/leader"));
        const std::vector<ComponentDefs> &members = content.teams.at("start/leader");
        REQUIRE(members.size() == 2); // in the team's order

        Registry registry;
        const std::vector<std::string> species{"charmander", "bulbasaur"};
        std::vector<EntityID> ids;
        for (std::size_t i = 0; i < members.size(); ++i)
        {
            CAPTURE(i);
            const EntityID id = content.prefabs.spawn(registry, members[i], {0.f, 0.f});
            content.prefabs.apply(registry, id, content.forms.at(species[i]));
            REQUIRE(registry.has<CreatureComponent>(id));
            CHECK(registry.get<CreatureComponent>(id)->species == f.assets.handle<Species>(species[i]));
            CHECK(registry.has<HealthComponent>(id));
            CHECK(registry.get<MovesetComponent>(id)->weights.has_value() == (i == 1)); // its slotWeights (D175)
            CHECK(registry.has<CollisionComponent>(id)); // the form's
            REQUIRE(registry.has<FreeMovementComponent>(id));
            CHECK(registry.get<FreeMovementComponent>(id)->speed == 48.f); // the template's
            CHECK_FALSE(registry.has<WildComponent>(id));
            CHECK_FALSE(registry.has<WanderAIComponent>(id));
            CHECK_FALSE(registry.has<InteractableComponent>(id));
            REQUIRE(registry.has<MovesetComponent>(id));
            ids.push_back(id);
        }
        CHECK(registry.get<CreatureComponent>(ids[0])->level == 6);
        CHECK(registry.get<MovesetComponent>(ids[0])->slots[0] == f.assets.handle<MoveMetadata>("tackle")); // its species'
        CHECK(registry.get<CreatureComponent>(ids[1])->level == 7);
        CHECK(registry.get<MovesetComponent>(ids[1])->count == 2);
        CHECK(registry.get<MovesetComponent>(ids[1])->slots[0] == f.assets.handle<MoveMetadata>("ember")); // its own
    }

    TEST_CASE("a team's member without a form, and a missing template for members, are errors of the scene")
    {
        TempFolder root("session_content_team_broken");
        writeTeam(root);
        root.write("prefabs/forms/bulbasaur.prefab.json", R"({"components": {}})"); // Charmander has none
        const ContentManifest manifest{"start", "player", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}};
        const std::string members = (root.path() / "scenes/start.scene.json").generic_string() +
                                    ": entities[1].components.team.members";
        const std::string noForm = "\n  " + members + "[0].species: 'charmander' has no form prefabs/forms/charmander "
                                                      "(run games/pokemon_rpg/scripts/import_pokemon.py)";
        CHECK(loadError(root, manifest) ==
              "Scenes: 3 content errors:" + noForm +
                  "\n  " + members + "[0].prefab: unknown prefab 'creatures/trained_base'" +
                  "\n  " + members + "[1].prefab: unknown prefab 'creatures/trained_base'");

        root.write("prefabs/creatures/trained_base.prefab.json", kTrainedBase);
        CHECK(loadError(root, manifest) == "Scenes: 1 content error:" + noForm);
    }

    // fixtures/evolution/: seed -> sprout -> bloom, cycle_a <-> cycle_b, lonely -> orphan.
    TEST_CASE("an effect without the clip a move plays it by is an error of the move")
    {
        CHECK(SessionContent::checkMoveEffects(*TestAssets::makeAssets({"creatures", "move_effects"}), "root").empty());

        TempFolder folder("move_effects_clips");
        folder.write("animations/fx/splash.anim.json", R"({"pixelsPerTile": 32, "clips": {"rise": {
            "image": "assets://fx/splash.png", "frame": [32, 16], "layout": "rows8", "durations": [6]}, "hit": {
            "image": "assets://fx/splash.png", "frame": [32, 16], "layout": "rows8", "durations": [6]}}})");
        folder.write("moves/splash.move.json", R"({"type": "normal", "category": "special", "power": 40, "cooldown": 1,
            "motion": {"type": "wave", "range": 2, "speed": 4, "width": 1, "depth": 0.5, "height": 0.25},
            "effects": {"cast": "fx/splash", "travel": "fx/splash", "hit": "fx/splash"}})");
        const std::string path = folder.path().string();
        const auto broken = TestAssets::makeAssets({"creatures", path.c_str()});
        CHECK(SessionContent::checkMoveEffects(*broken, "root") ==
              std::vector<std::string>{
                  "root/moves/splash.move.json: effects.cast: 'fx/splash' has no clip 'cast'",
                  "root/moves/splash.move.json: effects.travel: 'fx/splash' has no clip 'travel'", // no "end" is fine
                  "root/moves/splash.move.json: effects.hit: the clip 'hit' of 'fx/splash' is played once and must not loop"});
    }

    TEST_CASE("a knockback too fast for the time a hit hurts is an error of the move (D240)")
    {
        // 32 px a tile here: 480 px/s are 3 tiles in 0.2 s.
        TempFolder folder("knockback_limit");
        const auto move = [](const char *knockback)
        {
            return std::string(R"({"type": "normal", "category": "physical", "power": 40, "cooldown": 1, "knockback": )") +
                   knockback + R"(, "motion": {"type": "dash", "range": 1, "speed": 5}})";
        };
        folder.write("moves/hard.move.json", move("2.9"));
        folder.write("moves/too_hard.move.json", move("3.5"));
        const std::string path = folder.path().string();
        const auto assets = TestAssets::makeAssets({"creatures", path.c_str()});
        REQUIRE(assets->tileSize() == 32);
        CHECK(SessionContent::checkKnockback(*assets, 0.2f, "root") ==
              std::vector<std::string>{"root/moves/too_hard.move.json: knockback: must be at most 3 tiles with a "
                                       "battle.hurtTime of 0.2 s (got 3.5)"});
        CHECK(SessionContent::checkKnockback(*assets, 0.3f, "root").empty()); // slower
        CHECK(SessionContent::checkKnockback(*assets, 0.1f, "root").size() == 2);
    }

    TEST_CASE("what can be dropped needs a prefab that can lie on the ground (BS07)")
    {
        const TestSession f;
        TempFolder root("session_content_drops");
        root.write("species/dropper.species.json", R"({"types": ["grass"], "height": 1, "base": {"hp": 1, "attack": 1, "defense": 1,
            "spAttack": 1, "spDefense": 1, "speed": 1}, "moves": ["tackle"], "baseExp": 1, "growth": "fast",
            "drops": [{"item": "potion", "chance": 1}, {"item": "ball", "chance": 1}, {"item": "doubleHeal", "chance": 1},
                      {"item": "giftBox", "chance": 1}]})");
        const std::string path = root.path().string();
        const auto assets = TestAssets::makeAssets({"scripts", "creatures", path.c_str()});
        const std::string flat = R"("collider": {"size": [1, 1], "unit": "tiles", "solid": false})";
        root.write("prefabs/items/potion.prefab.json",
                   "{\"components\": {" + flat + R"(, "worldItem": {"item": "potion"}}})");
        root.write("prefabs/items/doubleHeal.prefab.json",
                   "{\"components\": {" + flat + R"(, "worldItem": {"item": "potion"}}})");
        root.write("prefabs/items/giftBox.prefab.json", R"({"components": {
            "collider": {"size": [1, 1], "unit": "tiles"}, "worldItem": {"item": "giftBox"}}})");
        auto prefabs = PrefabLibrary::load(root.path() / "prefabs", JsonMetadataSource{}, f.components, *assets);
        REQUIRE(prefabs.ok());

        const std::vector<std::string> ofSpecies{
            "content/species/dropper.species.json: drops[1].item: 'ball' has no prefab prefabs/items/ball to lie on the ground",
            "content/species/dropper.species.json: drops[2].item: prefabs/items/doubleHeal needs a worldItem of 'doubleHeal'",
            "content/species/dropper.species.json: drops[3].item: prefabs/items/giftBox needs a collider with \"solid\": false"};
        const auto check = [&](const std::string &item)
        { return SessionContent::checkDrops(*assets, prefabs.value(), TeamDropConfig{item, 1, 1.f}, "content"); };
        CHECK(check("") == ofSpecies); // members drop nothing
        CHECK(check("potion") == ofSpecies);

        std::vector<std::string> all = ofSpecies;
        all.push_back("game.json: teamDrops.item: 'ball' has no prefab prefabs/items/ball to lie on the ground");
        CHECK(check("ball") == all);
        all.back() = "game.json: teamDrops.item: unknown item 'gold'";
        CHECK(check("gold") == all);
    }

    TEST_CASE("the load stops at a drop without a prefab")
    {
        TempFolder root("session_content_team_drops");
        root.write("prefabs/player.prefab.json", R"({"components": {}})");
        root.write("scenes/start.scene.json", kScene);
        ContentManifest manifest{"start", "player", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}};
        CHECK(loadError(root, manifest).empty());
        manifest.teamDrops.item = "ball";
        CHECK(loadError(root, manifest) == "Drops: 1 content error:\n  game.json: teamDrops.item: 'ball' has no prefab "
                                           "prefabs/items/ball to lie on the ground");
        root.write("prefabs/items/ball.prefab.json", R"({"template": true, "components": {"worldItem": {}}})");
        CHECK(loadError(root, manifest).starts_with(
            "Drops: 1 content error:\n  game.json: teamDrops.item: prefabs/items/ball can't be dropped: "));
    }

    TEST_CASE("the load stops at a thrown item that doesn't exist or can't lie on the ground")
    {
        TempFolder root("session_content_capture");
        root.write("prefabs/player.prefab.json", R"({"components": {}})");
        root.write("scenes/start.scene.json", kScene);
        ContentManifest manifest{"start", "player", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}};
        manifest.capture.item = "gold";
        CHECK(loadError(root, manifest) == "Capture: 1 content error:\n  game.json: capture.item: unknown item 'gold'");
        manifest.capture.item = "ball";
        CHECK(loadError(root, manifest) == "Capture: 1 content error:\n  game.json: capture.item: 'ball' has no prefab "
                                           "prefabs/items/ball to lie on the ground");
    }

    TEST_CASE("an evolution chain that comes back, and an evolution without a form on either end, are errors")
    {
        const TestSession f;
        const auto assets = TestAssets::makeAssets({"creatures", "evolution"});
        TempFolder root("session_content_evolutions");
        for (const char *id : {"seed", "sprout", "bloom", "cycle_a", "cycle_b", "lonely"}) // not orphan
            root.write(std::string("prefabs/forms/") + id + ".prefab.json", R"({"components": {}})");
        auto prefabs = PrefabLibrary::load(root.path() / "prefabs", JsonMetadataSource{}, f.components, *assets);
        REQUIRE(prefabs.ok());

        const std::filesystem::path assetRoot = "content";
        const std::vector<std::string> errors = SessionContent::checkEvolutions(*assets, prefabs.value(), assetRoot);
        CHECK(errors == std::vector<std::string>{
                            "content/species/cycle_a.species.json: evolution.into: the chain cycle_a -> cycle_b -> "
                            "cycle_a comes back to 'cycle_a'",
                            "content/species/cycle_b.species.json: evolution.into: the chain cycle_b -> cycle_a -> "
                            "cycle_b comes back to 'cycle_b'",
                            "content/species/lonely.species.json: evolution.into: 'orphan' has no form "
                            "prefabs/forms/orphan to evolve into (run games/pokemon_rpg/scripts/import_pokemon.py)"});

        TempFolder bare("session_content_evolutions_bare");
        bare.write("prefabs/forms/sprout.prefab.json", R"({"components": {}})");
        auto few = PrefabLibrary::load(bare.path() / "prefabs", JsonMetadataSource{}, f.components, *assets);
        REQUIRE(few.ok());
        const std::vector<std::string> missing = SessionContent::checkEvolutions(*assets, few.value(), assetRoot);
        CHECK(std::ranges::find(missing, "content/species/seed.species.json: evolution: 'seed' has no form "
                                         "prefabs/forms/seed to evolve from (run games/pokemon_rpg/scripts/import_pokemon.py)") !=
              missing.end());
        CHECK(std::ranges::find(missing, "content/species/sprout.species.json: evolution.into: 'bloom' has no form "
                                         "prefabs/forms/bloom to evolve into (run games/pokemon_rpg/scripts/import_pokemon.py)") !=
              missing.end());
    }
}

} // namespace pokemon_rpg
