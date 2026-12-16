// Tests for SceneParser (pokemon_rpg/session/SceneParser.h): every problem of a scene
// is reported at its path. What a valid scene becomes is in
// SceneLibraryTests.cpp.
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "TestScenes.h"
#include "pokemon_rpg/session/SceneParser.h"

namespace pokemon_rpg
{
namespace
{
    using Errors = std::vector<std::string>;
    using nlohmann::json;

    // A valid scene of 2x1 tiles, for a test to break.
    json valid()
    {
        return json::parse(R"({
            "name": "Test", "size": [2, 1],
            "layers": [{"name": "ground", "tileset": "summer", "tiles": [[0, 1]]}],
            "spawns": {"default": [1, 1]},
            "entities": [{"id": "tree", "prefab": "tree", "at": [1, 1]}]
        })");
    }

    Errors errorsOf(const TestScenes &f, const json &scene)
    {
        const auto parsed = SceneParser::parse(scene, "test", f.prefabs, f.assets);
        return parsed.ok() ? Errors{} : parsed.error();
    }
}

TEST_SUITE("SceneParser")
{
    TEST_CASE("a valid scene has no errors")
    {
        TestScenes f;
        CHECK(errorsOf(f, valid()) == Errors{});
    }

    TEST_CASE("every missing key is listed, and anything but an object is one error")
    {
        TestScenes f;
        CHECK(errorsOf(f, json::object()) == Errors{"name: required key is missing", "size: required key is missing",
                                                    "layers: required key is missing",
                                                    "spawns: required key is missing",
                                                    "entities: required key is missing"});
        CHECK(errorsOf(f, json::array()) == Errors{"expected an object, got an array of 0"});
    }

    TEST_CASE("unknown keys are errors at every level")
    {
        TestScenes f;
        json scene = valid();
        scene["music"] = "x";
        scene["layers"][0]["opacity"] = 1;
        scene["entities"][0]["archetype"] = "x";
        CHECK(errorsOf(f, scene) == Errors{"layers[0].opacity: unknown key", "entities[0].archetype: unknown key",
                                           "music: unknown key"});
    }

    TEST_CASE("the size must be positive")
    {
        TestScenes f;
        json scene = valid();
        scene["size"] = {0, 1};
        CHECK(errorsOf(f, scene) == Errors{"size: width and height must be > 0"}); // the rows aren't compared with it
    }

    TEST_CASE("a layer must fit the size")
    {
        TestScenes f;
        json scene = valid();
        scene["layers"][0]["tiles"] = json::parse("[[0, 1], [0]]");
        CHECK(errorsOf(f, scene) == Errors{"layers[0].tiles: has 2 rows, the size needs 1",
                                           "layers[0].tiles[1]: has 1 tiles, the size needs 2"});
        scene["layers"] = json::array();
        CHECK(errorsOf(f, scene) == Errors{"layers: needs at least one layer"});
    }

    TEST_CASE("a layer needs a known tileset and tiles it has")
    {
        TestScenes f;
        json scene = valid();
        scene["layers"][0]["tiles"] = json::parse("[[4, -2]]");
        CHECK(errorsOf(f, scene) ==
              Errors{"layers[0].tiles: tile (0, 0): 4 is out of range, the tileset has 4 tiles",
                     "layers[0].tiles: tile (1, 0): -2 is out of range, the tileset has 4 tiles"});

        scene["layers"][0]["tileset"] = "winter";
        scene["layers"][0]["tiles"] = json::parse("[[0]]");
        CHECK(errorsOf(f, scene) == Errors{"layers[0].tileset: unknown Tileset 'winter'",
                                           "layers[0].tiles[0]: has 1 tiles, the size needs 2"});
    }

    TEST_CASE("the default spawn is required, and every spawn lies in the scene")
    {
        TestScenes f;
        json scene = valid();
        scene["spawns"] = json::parse(R"({"east": [2, 1], "far": [2.5, 1], "bad": [1]})");
        CHECK(errorsOf(f, scene) == Errors{"spawns.default: required key is missing",
                                           "spawns.bad: expected [x, y], got an array of 1",
                                           "spawns.far: is outside the scene"}); // the edge itself is inside
    }

    TEST_CASE("an entity needs a known prefab, a position and valid overrides")
    {
        TestScenes f;
        json scene = valid();
        scene["entities"] = json::parse(R"([
            {"prefab": "rock", "at": [1, 1]},
            {"prefab": "tree"},
            {"prefab": "creature", "at": [1, 1], "components": {"creature": {"level": [0, 2]}, "wandr": {}}},
            {"prefab": "pickup", "at": [1, 1]},
            {"prefab": "tree", "at": [1, 1], "components": 5}
        ])");
        CHECK(errorsOf(f, scene) ==
              Errors{"entities[0].prefab: unknown prefab 'rock'", "entities[1].at: required key is missing",
                     "entities[2].components.creature.level: must be >= 1",
                     "entities[2].components.wandr: unknown component",
                     "entities[3].components.worldItem.item: required key is missing",
                     "entities[4].components: expected an object, got 5"});
    }

    TEST_CASE("an interactable entity needs an id, wherever the component comes from")
    {
        TestScenes f;
        json scene = valid();
        scene["entities"] = json::parse(R"([
            {"prefab": "sign", "at": [1, 1]},
            {"prefab": "tree", "at": [1, 1], "components": {"interactable": {"interaction": "gift"}}},
            {"prefab": "sign", "at": [1, 1], "components": {"interactable": null}},
            {"prefab": "tree", "at": [1, 1]}
        ])");
        CHECK(errorsOf(f, scene) ==
              Errors{"entities[0].id: required for an entity with an \"interactable\" component",
                     "entities[1].id: required for an entity with an \"interactable\" component"});
    }

    TEST_CASE("ids are unique, not empty and without a slash")
    {
        TestScenes f;
        json scene = valid();
        scene["entities"] = json::parse(R"([
            {"id": "a", "prefab": "tree", "at": [1, 1]},
            {"id": "a", "prefab": "tree", "at": [1, 1]},
            {"id": "", "prefab": "tree", "at": [1, 1]},
            {"id": "house/door", "prefab": "tree", "at": [1, 1]}
        ])");
        CHECK(errorsOf(f, scene) == Errors{"entities[1].id: 'a' is used twice in this scene",
                                           "entities[2].id: must not be empty or contain '/'",
                                           "entities[3].id: must not be empty or contain '/'"});
    }
}

} // namespace pokemon_rpg
