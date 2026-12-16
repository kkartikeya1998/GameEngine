// Tests for ItemEffectRegistry (pokemon_rpg/content/metadata/ItemEffects.h): the
// built-in "heal" and "interaction" effects, and the problems reading them
// reports. Their value and reference checks are covered by GameAssetsTests.
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

#include "pokemon_rpg/content/metadata/ItemEffects.h"

namespace pokemon_rpg
{
using engine::JsonReader;

namespace
{
    using Errors = std::vector<std::string>;

    ItemEffectRegistry::List parse(const char *file, Errors &errors)
    {
        const nlohmann::json json = nlohmann::json::parse(file);
        JsonReader in(json, "", errors);
        return ItemEffectRegistry::withBuiltinEffects().parseList(in);
    }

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
        Errors errors;
        const auto effects = parse(R"({"effects": [{"type": "heal", "amount": 20},
                                                   {"type": "interaction", "interaction": "usePotion"}]})",
                                   errors);
        CHECK(errors == Errors{});
        REQUIRE(effects.size() == 2);
        CHECK(effects[0]->type == "heal");
        CHECK(as<HealEffect>(effects[0]).amount == 20);
        CHECK(as<InteractionEffect>(effects[1]).interactionId == "usePotion");
    }

    TEST_CASE("an unknown type and a missing, old or unknown key are reported with their path")
    {
        Errors errors;
        const auto effects = parse(R"({"effects": [{"type": "teleport", "to": 1}, {"type": "heal"},
                                                   {"type": "interaction", "id": "usePotion"}, {}, 5]})",
                                   errors);
        CHECK(effects.empty());
        CHECK(errors == Errors{"effects[0].type: unknown effect type 'teleport'",
                               "effects[1].amount: required key is missing",
                               "effects[2].interaction: required key is missing", "effects[2].id: unknown key",
                               "effects[3].type: required key is missing", "effects[4]: expected an object, got 5"});
    }
}

} // namespace pokemon_rpg
