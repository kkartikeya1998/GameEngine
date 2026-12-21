// Tests for the creature data (B02): types (pokemon_rpg/content/metadata/TypeInfo.h),
// species (Species.h) and the stats at a level (pokemon_rpg/ecs/battle/CreatureStats.h).
// Fixtures: tests/game/fixtures/creatures/, tests/game/fixtures/broken/creatures/.
#include <doctest/doctest.h>

#include <string>

#include "TempFolder.h"
#include "TestAssets.h"
#include "engine/utility/EngineExceptions.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"
#include "pokemon_rpg/ecs/battle/CreatureStats.h"

namespace pokemon_rpg
{
using engine::AssetLoadException;
using engine::TempFolder;

namespace
{
    std::string loadError(std::initializer_list<const char *> folders)
    {
        try
        {
            (void)TestAssets::makeAssets(folders); // only the exception matters
        }
        catch (const AssetLoadException &e)
        {
            return e.what();
        }
        return "";
    }

    // "\n  <file>: " for a file of fixtures/broken/creatures/.
    std::string in(const std::string &file)
    {
        return "\n  " + TestAssets::fixture(("broken/creatures/" + file).c_str()).generic_string() + ": ";
    }
}

TEST_SUITE("Species")
{
    TEST_CASE("types and species load, with names defaulting to the id")
    {
        const auto assets = TestAssets::makeAssets({"creatures"});
        const Species *bulbasaur = assets->find<Species>("bulbasaur");
        REQUIRE(bulbasaur != nullptr);
        CHECK(bulbasaur->name == "Bulbasaur");
        CHECK(bulbasaur->types == std::vector<std::string>{"grass"});
        CHECK(bulbasaur->height == 1.f);
        CHECK(bulbasaur->base.hp == 45);
        CHECK(bulbasaur->base.spAttack == 65);
        CHECK(bulbasaur->base.speed == 45);
        CHECK(assets->find<Species>("charmander")->types == std::vector<std::string>{"fire", "normal"});
        CHECK(bulbasaur->baseExp == 50);
        CHECK(bulbasaur->growth == Growth::MediumFast);
        CHECK_FALSE(bulbasaur->evolution.has_value());

        const TypeInfo *normal = assets->find<TypeInfo>("normal");
        REQUIRE(normal != nullptr);
        CHECK(normal->name == "normal");
        CHECK(normal->strong.empty());
    }

    TEST_CASE("a type multiplies by 2 when strong, 0.5 when weak, 0 when immune, else 1")
    {
        const auto assets = TestAssets::makeAssets({"creatures"});
        const TypeInfo &fire = *assets->find<TypeInfo>("fire");
        CHECK(fire.multiplierAgainst("grass") == 2.f);
        CHECK(fire.multiplierAgainst("fire") == 0.5f);
        CHECK(fire.multiplierAgainst("normal") == 1.f);
        CHECK(fire.multiplierAgainst("not_a_type") == 1.f);

        TypeInfo ghostly;
        ghostly.immune = {"normal"};
        CHECK(ghostly.multiplierAgainst("normal") == 0.f);
    }

    TEST_CASE("stats at a level follow the formula, in integer maths")
    {
        CHECK(CreatureStats::hpAt(45, 5) == 19);    // 450/100 = 4, + 5 + 10
        CHECK(CreatureStats::hpAt(90, 5) == 24);
        CHECK(CreatureStats::hpAt(45, 100) == 200); // 90 + 100 + 10
        CHECK(CreatureStats::statAt(49, 5) == 9);   // 490/100 = 4, + 5
        CHECK(CreatureStats::statAt(255, 100) == 515);

        const CreatureStatValues stats = CreatureStats::at(BaseStats{45, 49, 49, 65, 65, 45}, 10);
        CHECK(stats.maxHP == 29);
        CHECK(stats.attack == 14);
        CHECK(stats.defense == 14);
        CHECK(stats.spAttack == 18);
        CHECK(stats.spDefense == 18);
        CHECK(stats.speed == 14);
    }

    TEST_CASE("a species reads its growth and its evolution")
    {
        const auto assets = TestAssets::makeAssets({"creatures", "evolution"});
        const Species *seed = assets->find<Species>("seed");
        REQUIRE(seed != nullptr);
        CHECK(seed->baseExp == 60);
        CHECK(seed->growth == Growth::MediumSlow);
        REQUIRE(seed->evolution.has_value());
        CHECK(seed->evolution->into == "sprout");
        CHECK(seed->evolution->level == 7);
        CHECK_FALSE(assets->find<Species>("bloom")->evolution.has_value());
    }

    TEST_CASE("a species reads its drops, the quantity 1 if left out - without the key it has none")
    {
        TempFolder root("species_drops");
        root.write("species/dropper.species.json", R"({"types": ["grass"], "height": 1, "base": {"hp": 1, "attack": 1, "defense": 1,
            "spAttack": 1, "spDefense": 1, "speed": 1}, "moves": ["tackle"], "baseExp": 1, "growth": "fast",
            "drops": [{"item": "potion", "chance": 0.25}, {"item": "ball", "quantity": 3, "chance": 1}]})");
        const std::string path = root.path().string();
        const auto assets = TestAssets::makeAssets({"scripts", "creatures", path.c_str()});
        const std::vector<ItemDrop> &drops = assets->find<Species>("dropper")->drops;
        REQUIRE(drops.size() == 2);
        CHECK(drops[0].item == "potion");
        CHECK(drops[0].quantity == 1);
        CHECK(drops[0].chance == 0.25f);
        CHECK(drops[1].item == "ball");
        CHECK(drops[1].quantity == 3);
        CHECK(drops[1].chance == 1.f);
        CHECK(assets->find<Species>("bulbasaur")->drops.empty());
    }

    TEST_CASE("broken types and species stop the load with every problem")
    {
        const std::string error = loadError({"broken/creatures"});
        const auto lists = [&](const std::string &line) { return error.find(line) != std::string::npos; };
        CAPTURE(error);

        CHECK(error.starts_with("AssetDatabase: 22 content errors:"));
        CHECK(lists(in("species/unknownKey.species.json") + "base.luck: unknown key"));
        CHECK(lists(in("species/noTypes.species.json") + "types: needs 1 or 2 types (got 0)"));
        CHECK(lists(in("species/badStats.species.json") + "types[0]: unknown Type 'dragon'"));
        CHECK(lists(in("species/badStats.species.json") + "base.hp: must be between 1 and 255 (got 0)"));
        CHECK(lists(in("species/badStats.species.json") + "base.attack: must be between 1 and 255 (got 256)"));
        CHECK(lists(in("species/threeTypes.species.json") + "types: needs 1 or 2 types (got 3)"));
        CHECK(lists(in("species/threeTypes.species.json") + "types[2]: 'fire' is listed twice"));
        CHECK(lists(in("types/fire.type.json") + "strong[1]: unknown Type 'ice'"));
        CHECK(lists(in("types/fire.type.json") + "immune[0]: 'grass' is listed more than once"));
        CHECK(lists(in("types/grass.type.json") + "strong[1]: 'grass' is listed more than once"));
        CHECK(lists(in("species/badGrowth.species.json") +
                    "growth: expected one of \"fast\", \"mediumFast\", \"mediumSlow\", \"slow\", got \"medium\""));
        CHECK(lists(in("species/badGrowth.species.json") + "evolution.method: unknown key"));
        CHECK(lists(in("species/badExp.species.json") + "baseExp: must be between 1 and 1000 (got 0)"));
        CHECK(lists(in("species/badExp.species.json") + "height: must be > 0 (got 0)"));
        CHECK(lists(in("species/badExp.species.json") + "evolution.into: unknown Species 'missingno'"));
        CHECK(lists(in("species/badExp.species.json") + "evolution.level: must be between 2 and 100 (got 1)"));
        CHECK(lists(in("species/badDrops.species.json") + "drops[0].item: unknown Item 'missing'"));
        CHECK(lists(in("species/badDrops.species.json") + "drops[0].quantity: must be >= 1 (got 0)"));
        CHECK(lists(in("species/badDrops.species.json") + "drops[0].chance: must be > 0 and <= 1 (got 0)"));
        CHECK(lists(in("species/badDrops.species.json") + "drops[1].item: unknown Item 'missing'"));
        CHECK(lists(in("species/badDrops.species.json") + "drops[1].chance: must be > 0 and <= 1 (got 1.5)"));
        CHECK(lists(in("species/selfEvolution.species.json") + "evolution.into: a species can't evolve into itself"));
    }
}

} // namespace pokemon_rpg
