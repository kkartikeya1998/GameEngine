// Tests for InteractionAssetMetadata::read
// (pokemon_rpg/content/metadata/InteractionAssetMetadata.h): steps in order through a
// StepRegistry, and the optional "repeatable" flag (D6).
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "pokemon_rpg/content/metadata/InteractionAssetMetadata.h"
#include "pokemon_rpg/content/metadata/StepRegistry.h"

namespace pokemon_rpg
{
using engine::JsonReader;

namespace
{
    using Errors = std::vector<std::string>;

    InteractionAssetMetadata read(const char *file, Errors &errors)
    {
        const nlohmann::json json = nlohmann::json::parse(file);
        JsonReader in(json, "", errors);
        InteractionAssetMetadata meta =
            InteractionAssetMetadata::read(in, "route1/gift", StepRegistry::withBuiltinSteps());
        in.finish();
        return meta;
    }
}

TEST_SUITE("InteractionAssetMetadata")
{
    TEST_CASE("steps are parsed in order and an interaction is not repeatable by default")
    {
        Errors errors;
        const auto meta = read(R"({"steps": [{"type": "dialogue", "text": "Hi."},
                                             {"type": "grant_item", "item": "potion"}]})",
                               errors);
        CHECK(errors == Errors{});
        CHECK(meta.name == "route1/gift");
        CHECK_FALSE(meta.repeatable);
        REQUIRE(meta.steps.size() == 2);
        CHECK(meta.steps[0]->type == "dialogue");
        CHECK(meta.steps[1]->type == "grant_item");
    }

    TEST_CASE("\"repeatable\": true opts in, and a non-boolean is an error")
    {
        Errors errors;
        CHECK(read(R"({"repeatable": true, "steps": []})", errors).repeatable);
        CHECK(errors == Errors{});

        (void)read(R"({"repeatable": "yes", "steps": []})", errors); // only the error matters
        CHECK(errors == Errors{"repeatable: expected true or false, got \"yes\""});
    }
}

} // namespace pokemon_rpg
