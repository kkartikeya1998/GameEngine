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

    // A 4x2 scene with two wanderers, a tree and a swarm, placed first.
    json withSwarm(const char *swarm)
    {
        json scene = valid();
        scene["size"] = {4, 2};
        scene["layers"][0]["tiles"] = json::parse("[[0, 1, 0, 1], [0, 1, 0, 1]]");
        scene["entities"] = json::parse(R"([
            {"prefab": "flock", "at": [2, 1], "components": {}},
            {"id": "a", "prefab": "creature", "at": [1, 1]},
            {"id": "b", "prefab": "creature", "at": [2, 1]},
            {"id": "tree", "prefab": "tree", "at": [3, 1]}
        ])");
        scene["entities"][0]["components"]["swarm"] = json::parse(swarm);
        return scene;
    }

    // A 5x3 scene with these areas.
    json withAreas(const char *areas)
    {
        json scene = valid();
        scene["size"] = {5, 3};
        scene["layers"][0]["tiles"] = json::parse("[[0, 1, 0, 1, 0], [0, 1, 0, 1, 0], [0, 1, 0, 1, 0]]");
        scene["areas"] = json::parse(areas);
        return scene;
    }

    // A 5x3 scene with the area "field" at its top right (x 2-5, y 0-2) and the
    // leader of a team at `at`. Its box is half a tile wide and a quarter deep.
    json withTeam(const char *field, const char *at)
    {
        json scene = withAreas(R"({"field": {"at": [2, 0], "size": [3, 2]}})");
        scene["entities"] = json::parse(R"([{"id": "leader", "prefab": "creature", "components": {
            "wander": null, "movement": {"speed": 60}, "interactable": {"interaction": "gift"},
            "team": {"members": [{"species": "charmander", "level": 5}]}}}])");
        scene["entities"][0]["at"] = json::parse(at);
        scene["entities"][0]["components"]["team"]["field"] = field;
        return scene;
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

    TEST_CASE("areas are optional, and may touch the scene's edge and each other (D150)")
    {
        TestScenes f;
        CHECK(errorsOf(f, withAreas("{}")) == Errors{}); // valid() has no "areas" at all
        CHECK(errorsOf(f, withAreas(R"({"field": {"at": [1, 0.5], "size": [3.5, 2.25]}})")) == Errors{});
        CHECK(errorsOf(f, withAreas(R"({"all": {"at": [0, 0], "size": [5, 3]},
                                        "corner": {"at": [2, 1], "size": [3, 2]}})")) == Errors{}); // the smallest size
        // Rounding may leave the edge, or the smallest size, by a hair.
        CHECK(errorsOf(f, withAreas(R"({"hair": {"at": [-0.0005, 1.0005], "size": [2.9995, 2]}})")) == Errors{});
    }

    TEST_CASE("an area lies in the scene")
    {
        TestScenes f;
        CHECK(errorsOf(f, withAreas(R"({
            "a_left": {"at": [-0.5, 0], "size": [3, 2]},
            "b_above": {"at": [0, -0.5], "size": [3, 2]},
            "c_wide": {"at": [1.5, 0], "size": [4, 2]},
            "d_high": {"at": [0, 1.5], "size": [3, 2]},
            "e_beyond": {"at": [6, 0], "size": [3, 2]},
            "f_around": {"at": [-1, 0], "size": [7, 2]}
        })")) == Errors{"areas.a_left.at: is outside the scene", "areas.b_above.at: is outside the scene",
                        "areas.c_wide.size: reaches out of the scene", "areas.d_high.size: reaches out of the scene",
                        "areas.e_beyond.at: is outside the scene", "areas.f_around.at: is outside the scene",
                        "areas.f_around.size: reaches out of the scene"});
    }

    TEST_CASE("an area is at least 3x2 tiles")
    {
        TestScenes f;
        CHECK(errorsOf(f, withAreas(R"({
            "a_narrow": {"at": [0, 0], "size": [2.5, 3]},
            "b_low": {"at": [0, 0], "size": [5, 1.5]},
            "c_negative": {"at": [4, 2], "size": [-3, -2]}
        })")) == Errors{"areas.a_narrow.size: must be at least 3x2 tiles",
                        "areas.b_low.size: must be at least 3x2 tiles",
                        "areas.c_negative.size: must be at least 3x2 tiles"});
    }

    TEST_CASE("every problem of an area is listed at its path")
    {
        TestScenes f;
        CHECK(errorsOf(f, withAreas(R"({
            "a_empty": {},
            "b_types": {"at": [1], "size": "big"},
            "c_unknown": {"at": [0, 0], "size": [3, 2], "colour": "red"},
            "d_half": {"at": [9, 0], "size": 3},
            "e_number": 5
        })")) == Errors{"areas.a_empty.at: required key is missing", "areas.a_empty.size: required key is missing",
                        "areas.b_types.at: expected [x, y], got an array of 1",
                        "areas.b_types.size: expected [x, y], got \"big\"", "areas.c_unknown.colour: unknown key",
                        "areas.d_half.size: expected [x, y], got 3", "areas.d_half.at: is outside the scene",
                        "areas.e_number: expected an object, got 5"});
        CHECK(errorsOf(f, withAreas("[]")) == Errors{"areas: expected an object, got an array of 0"});
    }

    TEST_CASE("areas aren't compared with a scene size that is wrong itself")
    {
        TestScenes f;
        json scene = withAreas(R"({"far": {"at": [-9, 0], "size": [99, 2]}, "small": {"at": [0, 0], "size": [1, 1]}})");
        scene["size"] = {0, 3};
        CHECK(errorsOf(f, scene) == Errors{"size: width and height must be > 0",
                                           "areas.small.size: must be at least 3x2 tiles"});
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

    TEST_CASE("a swarm names wanderers of its scene, placed before or after it")
    {
        TestScenes f;
        CHECK(errorsOf(f, withSwarm(R"({"leader": "a", "members": ["b"], "roam": [2, 1]})")) == Errors{}); // to the edge
        CHECK(errorsOf(f, withSwarm(R"({"members": ["a", "b"], "roam": [1, 0.5]})")) == Errors{});
    }

    TEST_CASE("a swarm's creatures exist, wander and are in one swarm only")
    {
        TestScenes f;
        CHECK(errorsOf(f, withSwarm(R"({"leader": "ghost", "members": ["b", "tree", "b", ""], "roam": [1, 1]})")) ==
              Errors{"entities[0].components.swarm.leader: no entity 'ghost' in this scene",
                     "entities[0].components.swarm.members[1]: 'tree' needs \"wander\" to be in a swarm",
                     "entities[0].components.swarm.members[2]: 'b' is in a swarm already",
                     "entities[0].components.swarm.members[3]: no entity '' in this scene"});

        json twice = withSwarm(R"({"leader": "a", "members": ["b"], "roam": [1, 1]})");
        twice["entities"].push_back(twice["entities"][0]);
        CHECK(errorsOf(f, twice) == Errors{"entities[4].components.swarm.leader: 'a' is in a swarm already",
                                           "entities[4].components.swarm.members[0]: 'b' is in a swarm already"});
    }

    TEST_CASE("a swarm's creature can't have allowedTiles: the territory replaces them")
    {
        TestScenes f;
        json scene = withSwarm(R"({"members": ["a", "b"], "roam": [1, 1]})");
        scene["entities"][2]["components"] = json::parse(R"({"wander": {"allowedTiles": [[1, 1]]}})");
        CHECK(errorsOf(f, scene) == Errors{"entities[0].components.swarm.members[1]: 'b' can't have "
                                           "\"wander.allowedTiles\": the swarm's territory replaces them"});
    }

    TEST_CASE("the creatures of a swarm with a battle are creatures (D132)")
    {
        TestScenes f;
        CHECK(errorsOf(f, withSwarm(R"({"leader": "a", "members": ["b"], "roam": [1, 1], "battle": {"atOnce": 3}})")) ==
              Errors{});

        // The tree wanders now, but it is no creature.
        json scene = withSwarm(R"({"leader": "tree", "members": ["b"], "roam": [1, 1]})");
        scene["entities"][3]["components"] = json::parse(R"({"wander": {"speed": 60}})");
        CHECK(errorsOf(f, scene) == Errors{}); // enough to roam together
        scene["entities"][0]["components"]["swarm"]["battle"] = json::parse(R"({"atOnce": 3})");
        CHECK(errorsOf(f, scene) == Errors{"entities[0].components.swarm.leader: 'tree' needs \"creature\" to be in a "
                                           "swarm with a \"battle\""});
    }

    TEST_CASE("a swarm's territory lies in the scene")
    {
        TestScenes f;
        for (const char *roam : {"[2.5, 1]", "[1, 1.5]"})
        {
            CAPTURE(roam);
            const std::string swarm = std::string(R"({"members": ["a", "b"], "roam": )") + roam + "}";
            CHECK(errorsOf(f, withSwarm(swarm.c_str())) ==
                  Errors{"entities[0].components.swarm.roam: the territory leaves the scene"});
        }
    }

    TEST_CASE("a team's leader stands beside its field, and may touch it (D145)")
    {
        TestScenes f;
        for (const char *at : {"[1, 1]", "[1.75, 1]", "[3, 2.25]"}) // apart, touching its left edge, and its lower one
        {
            CAPTURE(at);
            CHECK(errorsOf(f, withTeam("field", at)) == Errors{});
        }
        for (const char *at : {"[1.8, 1]", "[3, 2.2]", "[3.5, 1]"}) // partly in it, twice, and wholly
        {
            CAPTURE(at);
            CHECK(errorsOf(f, withTeam("field", at)) ==
                  Errors{"entities[0].components.team.field: the leader stands in 'field', it must stand beside it"});
        }
    }

    TEST_CASE("a team's field is an area of its scene")
    {
        TestScenes f;
        CHECK(errorsOf(f, withTeam("pond", "[1, 1]")) ==
              Errors{"entities[0].components.team.field: no area 'pond' in this scene"});
        json scene = withTeam("field", "[1, 1]");
        scene.erase("areas");
        CHECK(errorsOf(f, scene) == Errors{"entities[0].components.team.field: no area 'field' in this scene"});

        // An area that is wrong itself isn't also reported as missing.
        scene["areas"] = json::parse(R"({"field": {"at": [2, 0]}})");
        CHECK(errorsOf(f, scene) == Errors{"areas.field.size: required key is missing"});
    }

    TEST_CASE("a creature that doesn't compile isn't also reported as a wrong member")
    {
        TestScenes f;
        json scene = withSwarm(R"({"members": ["a", "b"], "roam": [1, 1]})");
        scene["entities"][1]["prefab"] = "missing";
        CHECK(errorsOf(f, scene) == Errors{"entities[1].prefab: unknown prefab 'missing'"});
    }
}

} // namespace pokemon_rpg
