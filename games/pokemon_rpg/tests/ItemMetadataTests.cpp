// Tests for ItemMetadata::read (pokemon_rpg/content/metadata/ItemMetadata.h): the
// defaults, the category names and the "effects" list. Unknown keys and
// categories are covered by GameAssetsTests.
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "pokemon_rpg/content/metadata/ItemMetadata.h"

namespace pokemon_rpg
{
using engine::JsonReader;

namespace
{
    ItemMetadata read(const nlohmann::json &file)
    {
        std::vector<std::string> errors;
        JsonReader in(file, "", errors);
        ItemMetadata item = ItemMetadata::read(in, "thing", ItemEffectRegistry::withBuiltinEffects());
        in.finish();
        CHECK(errors == std::vector<std::string>{});
        return item;
    }
}

TEST_SUITE("ItemMetadata")
{
    TEST_CASE("every key is optional, and the name defaults to the id")
    {
        const ItemMetadata item = read(nlohmann::json::object());
        CHECK(item.name == "thing");
        CHECK(item.description.empty());
        CHECK(item.category == ItemCategory::Misc);
        CHECK(item.icon.empty());
        CHECK(item.maxStack == 99);
        CHECK(item.effects.empty());
    }

    TEST_CASE("effects are read in order")
    {
        const ItemMetadata potion = read(nlohmann::json::parse(R"({
            "category": "key_item",
            "effects": [{"type": "heal", "amount": 10}, {"type": "interaction", "interaction": "usePotion"}]
        })"));
        CHECK(potion.category == ItemCategory::KeyItem);
        REQUIRE(potion.effects.size() == 2);
        CHECK(potion.effects[0]->type == "heal");
        CHECK(potion.effects[1]->type == "interaction");
    }
}

} // namespace pokemon_rpg
