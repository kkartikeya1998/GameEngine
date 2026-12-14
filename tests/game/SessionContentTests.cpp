// Tests for SessionContent (game/session/SessionContent.h): the prefabs, scenes
// and player that game.json names, and the errors that stop the start, one
// stage at a time. Broken content is written to a temp folder and checked
// against the assets of fixtures/session/ (TestSession.h).
#include <doctest/doctest.h>

#include <string>

#include "../engine/TempFolder.h"
#include "TestSession.h"
#include "engine/utility/EngineExceptions.h"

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
        CHECK(f.content.prefabs.size() == 2);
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
        CHECK(loadError(root, {"start", "player", {}}) ==
              "Prefabs: 1 content error:\n  " + (root.path() / "prefabs/player.prefab.json").generic_string() +
                  ": components.health.max: must be >= 1");
    }

    TEST_CASE("broken scenes and an unknown player are listed together")
    {
        TempFolder root("session_content_scene");
        root.write("prefabs/tree.prefab.json", R"({"components": {}})");
        root.write("scenes/start.scene.json", "[]");
        CHECK(loadError(root, {"start", "player", {}}) ==
              "Scenes: 2 content errors:\n  " + (root.path() / "scenes/start.scene.json").generic_string() +
                  ": expected an object, got an array of 0" +
                  "\n  game.json: player.prefab: unknown prefab 'player'");
    }

    TEST_CASE("an unknown start scene and a template as the player are errors of game.json")
    {
        TempFolder root("session_content_manifest");
        root.write("prefabs/base.prefab.json", R"({"template": true, "components": {"movement": {}}})");
        root.write("scenes/start.scene.json", kScene);
        CHECK(loadError(root, {"strat", "base", {}}) ==
              "Scenes: 2 content errors:"
              "\n  game.json: startScene: unknown scene 'strat'"
              "\n  game.json: player.components.movement.speed: required key is missing");
    }
}
