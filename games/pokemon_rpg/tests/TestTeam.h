#pragma once
// A scene with a led team, for tests of the battle it fights (trainer_battle
// T06a), loaded from a temp folder against the assets of TestSession. All
// grass, 64 px tiles, every box 16 x 16 but for the forms' (32 x 16).
//
// "start" (20x12): the leader "start/leader" (a level 5 Bulbasaur, 19 HP, whose
// script is battleThenGift) stands left of its field, level with the middle, and
// the player (a level 10 Bulbasaur, 29 HP) appears a tile below it. Its members: a
// level 6 Charmander (20 HP), then a level 7 Bulbasaur (23 HP). In the field: a wild
// Charmander, an NPC and a potion; outside it another wild Charmander.
// "second" (20x12) has nobody; its default spawn is where the field's edge
// was in "start", inside it.
#include <string>

#include "TempFolder.h"
#include "TestSession.h"
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
struct TestTeam
{
    static constexpr engine::FloatRect kField{{512.f, 256.f}, {384.f, 192.f}}; // 6 x 3 tiles at (8, 4)
    static constexpr engine::Vec2f kOpponentPlace{608.f, 352.f}; // a quarter of 384 from the left edge
    static constexpr engine::Vec2f kPlayerPlace{800.f, 352.f};
    static constexpr engine::Vec2f kLeader{448.f, 352.f}; // where each stands in "start"
    static constexpr engine::Vec2f kPlayer{448.f, 416.f};
    static constexpr engine::Vec2f kWildInside{768.f, 320.f};
    static constexpr engine::Vec2f kNpcInside{608.f, 416.f};
    static constexpr engine::Vec2f kItemInside{704.f, 288.f};
    static constexpr engine::Vec2f kWildOutside{1024.f, 576.f};
    static constexpr engine::Vec2f kSecondSpawn{528.f, 352.f};

    // `name`: the temp folder's, its own for each test case.
    explicit TestTeam(const std::string &name) : root(name), content(write(root, loaded)) {}

    engine::TempFolder root;
    TestSession loaded; // the assets and the component registry
    SessionContent content;

private:
    static std::string scene(const std::string &spawn, const std::string &areas, const std::string &entities)
    {
        std::string rows;
        for (int y = 0; y < 12; ++y)
        {
            rows += y == 0 ? "[" : ", [";
            for (int x = 0; x < 20; ++x)
                rows += x == 0 ? "0" : ", 0";
            rows += "]";
        }
        return R"({"name": "S", "size": [20, 12], "spawns": {"default": )" + spawn + "}, \"areas\": " + areas +
               R"(, "layers": [{"name": "ground", "tileset": "grass", "tiles": [)" + rows + "]}], \"entities\": [" +
               entities + "]}";
    }

    static SessionContent write(const engine::TempFolder &root, const TestSession &loaded)
    {
        const std::string box = R"("collider": {"size": [0.25, 0.25], "unit": "tiles"})";
        root.write("prefabs/player.prefab.json", R"({"components": {)" + box + R"(,
            "movement": {"speed": 128}, "playerControl": {}, "inventory": {},
            "creature": {"species": "bulbasaur", "level": [10, 10]}}})");
        root.write("prefabs/leader.prefab.json", R"({"components": {)" + box + R"(,
            "movement": {"speed": 60}, "creature": {"species": "bulbasaur", "level": [5, 5]},
            "interactable": {"interaction": "battleThenGift"}}})");
        root.write("prefabs/wild.prefab.json", R"({"components": {)" + box + R"(,
            "creature": {"species": "charmander", "level": [3, 3]}, "wild": {}}})");
        root.write("prefabs/fox.prefab.json", R"({"components": {)" + box + R"(, "npc": {}}})");
        root.write("prefabs/potion.prefab.json", R"({"components": {
            "collider": {"size": [0.25, 0.25], "unit": "tiles", "solid": false}, "worldItem": {"item": "potion"}}})");
        root.write("prefabs/creatures/trained_base.prefab.json",
                   R"({"template": true, "components": {"movement": {"speed": 60}}})");
        for (const char *id : {"bulbasaur", "charmander"})
            root.write(std::string("prefabs/forms/") + id + ".prefab.json",
                       R"({"components": {"collider": {"size": [0.5, 0.25], "unit": "tiles"}}})");
        root.write("scenes/start.scene.json", scene("[7, 6.5]", R"({"pond": {"at": [8, 4], "size": [6, 3]}})", R"(
            {"id": "leader", "prefab": "leader", "at": [7, 5.5], "components": {"team": {"field": "pond", "members": [
                {"species": "charmander", "level": 6}, {"species": "bulbasaur", "level": 7}]}}},
            {"prefab": "wild", "at": [12, 5]},
            {"prefab": "fox", "at": [9.5, 6.5]},
            {"prefab": "potion", "at": [11, 4.5]},
            {"prefab": "wild", "at": [16, 9]})"));
        root.write("scenes/second.scene.json", scene("[8.25, 5.5]", "{}", ""));
        return loaded.loadFrom(root.path(), loaded.manifest);
    }
};

} // namespace pokemon_rpg
