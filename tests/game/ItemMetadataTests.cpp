// Tests for ItemMetadata::fromJson (game/content/metadata/ItemMetadata.h):
// the "effects" list, and the "healAmount" and "interactionId" keys it
// replaced (removed in S30: a parse error).
#include <doctest/doctest.h>

#include "game/content/metadata/ItemMetadata.h"

namespace
{
    ItemMetadata parse(const nlohmann::json &entry)
    {
        return ItemMetadata::fromJson("item", entry, ItemEffectRegistry::withBuiltinEffects());
    }
}

TEST_SUITE("ItemMetadata")
{
    TEST_CASE("effects are parsed in order, and an item without them has none")
    {
        const ItemMetadata potion = parse(
            {{"effects", {{{"type", "heal"}, {"amount", 10}}, {{"type", "interaction"}, {"id", "usePotion"}}}}});
        REQUIRE(potion.effects.size() == 2);
        CHECK(potion.effects[0]->type == "heal");
        CHECK(potion.effects[1]->type == "interaction");

        CHECK(parse({{"displayName", "Ball"}}).effects.empty());
    }

    TEST_CASE("the removed healAmount and interactionId keys are a parse error")
    {
        CHECK_THROWS_WITH(parse({{"healAmount", 10}}),
                          "ItemMetadata: \"healAmount\" is no longer supported; write \"effects\" instead");
        CHECK_THROWS_WITH(parse({{"interactionId", "usePotion"}}),
                          "ItemMetadata: \"interactionId\" is no longer supported; write \"effects\" instead");
        CHECK_THROWS(parse({{"healAmount", 0}, {"effects", nlohmann::json::array()}}));
    }
}
