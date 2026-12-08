// Tests for ItemEffectRegistry (game/content/metadata/ItemEffects.h): the
// built-in "heal" and "interaction" effects, unknown types, and the
// "effect <i> (<type>)" wording of their validators.
#include <doctest/doctest.h>

#include <memory>
#include <stdexcept>

#include "game/content/metadata/ItemEffects.h"

namespace
{
    template <typename T>
    const T &as(const std::shared_ptr<const ItemEffect> &effect)
    {
        const T *typed = dynamic_cast<const T *>(effect.get());
        REQUIRE(typed != nullptr);
        return *typed;
    }
}

TEST_SUITE("ItemEffectRegistry")
{
    TEST_CASE("heal and interaction parse into their structs and remember their type string")
    {
        const ItemEffectRegistry effects = ItemEffectRegistry::withBuiltinEffects();
        const auto heal = effects.parse({{"type", "heal"}, {"amount", 20}});
        CHECK(heal->type == "heal");
        CHECK(as<HealEffect>(heal).amount == 20);
        CHECK(as<InteractionEffect>(effects.parse({{"type", "interaction"}, {"id", "usePotion"}})).interactionId ==
              "usePotion");
    }

    TEST_CASE("an unknown type or a missing required key throws")
    {
        const ItemEffectRegistry effects = ItemEffectRegistry::withBuiltinEffects();
        CHECK_THROWS_WITH_AS(effects.parse({{"type", "teleport"}}), "ItemMetadata: unknown effect type: teleport",
                             std::runtime_error);
        CHECK_THROWS(effects.parse({{"type", "heal"}}));        // no amount
        CHECK_THROWS(effects.parse({{"type", "interaction"}})); // no id
    }

    TEST_CASE("a heal below 1 and an empty interaction id are reported as effect <index> (<type>)")
    {
        const ItemEffectRegistry effects = ItemEffectRegistry::withBuiltinEffects();
        ValidationContext ctx("f.json", "Item", "x");
        effects.validate(*effects.parse({{"type", "heal"}, {"amount", 0}}), 2, ctx);
        effects.validate(*effects.parse({{"type", "interaction"}, {"id", ""}}), 3, ctx);
        REQUIRE(ctx.errors().size() == 2);
        CHECK(ctx.errors()[0].ends_with("x: Item: effect 2 (heal): amount must be >= 1 (got 0)"));
        CHECK(ctx.errors()[1].ends_with("x: Item: effect 3 (interaction): id is required"));
    }
}
