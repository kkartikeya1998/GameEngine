// Tests for ItemMetadata::fromJson (game/content/metadata/ItemMetadata.h):
// the "effects" list, and the deprecated "healAmount" and "interactionId"
// fields it replaced in S22 (read as effects, with a WARN).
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

    TEST_CASE("the deprecated healAmount and interactionId are read as effects")
    {
        const ItemMetadata legacy = parse({{"healAmount", 10}, {"interactionId", "usePotion"}});
        REQUIRE(legacy.effects.size() == 2);
        const auto *heal = dynamic_cast<const HealEffect *>(legacy.effects[0].get());
        REQUIRE(heal != nullptr);
        CHECK(heal->amount == 10);
        const auto *use = dynamic_cast<const InteractionEffect *>(legacy.effects[1].get());
        REQUIRE(use != nullptr);
        CHECK(use->interactionId == "usePotion");

        CHECK(parse({{"healAmount", 0}}).effects.empty()); // 0 meant "no heal"
    }

    TEST_CASE("a deprecated field together with effects is a parse error")
    {
        const nlohmann::json effects = {{{"type", "heal"}, {"amount", 1}}};
        CHECK_THROWS_WITH(parse({{"healAmount", 10}, {"effects", effects}}),
                          "ItemMetadata: \"healAmount\" and \"effects\" together; use only \"effects\"");
        CHECK_THROWS(parse({{"healAmount", 0}, {"effects", effects}}));
        CHECK_THROWS(parse({{"interactionId", "usePotion"}, {"effects", effects}}));
    }
}
