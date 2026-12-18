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
#include "engine/utility/EngineExceptions.h"

namespace pokemon_rpg
{
using engine::AssetLoadException;
using engine::JsonMetadataSource;
using engine::PrefabLibrary;
using engine::TempFolder;

namespace
{
    constexpr const char *kScene = R"({"name": "S", "size": [1, 1], "spawns": {"default": [0, 0]}, "entities": [],
                                       "layers": [{"name": "ground", "tileset": "grass", "tiles": [[0]]}]})";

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
        root.write("prefabs/base.prefab.json", R"({"template": true, "components": {"movement": {}}})");
        root.write("scenes/start.scene.json", kScene);
        CHECK(loadError(root, {"strat", "base", {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}}) ==
              "Scenes: 2 content errors:"
              "\n  game.json: startScene: unknown scene 'strat'"
              "\n  game.json: player.components.movement.speed: required key is missing");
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

    // fixtures/evolution/: seed -> sprout -> bloom, cycle_a <-> cycle_b, lonely -> orphan.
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
