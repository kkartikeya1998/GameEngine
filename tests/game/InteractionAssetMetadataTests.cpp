// Tests for InteractionAssetMetadata::fromJson
// (game/content/metadata/InteractionAssetMetadata.h): steps in order through a
// StepRegistry, and the optional "repeatable" flag (D6).
#include <doctest/doctest.h>

#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/content/metadata/StepRegistry.h"

TEST_SUITE("InteractionAssetMetadata")
{
    TEST_CASE("steps are parsed in order and an interaction is not repeatable by default")
    {
        const nlohmann::json entry = {{"steps",
                                       {{{"type", "dialogue"}, {"text", "Hi."}},
                                        {{"type", "grant_item"}, {"itemId", "potion"}}}}};
        const auto meta = InteractionAssetMetadata::fromJson("gift", entry, StepRegistry::withBuiltinSteps());
        CHECK(meta.name == "gift");
        CHECK_FALSE(meta.repeatable);
        REQUIRE(meta.steps.size() == 2);
        CHECK(meta.steps[0]->type == "dialogue");
        CHECK(meta.steps[1]->type == "grant_item");
    }

    TEST_CASE("\"repeatable\": true opts in, and a non-boolean is a parse error")
    {
        const StepRegistry steps = StepRegistry::withBuiltinSteps();
        nlohmann::json entry = {{"repeatable", true}, {"steps", {{{"type", "dialogue"}, {"text", "Meow!"}}}}};
        CHECK(InteractionAssetMetadata::fromJson("talk", entry, steps).repeatable);

        entry["repeatable"] = "yes";
        CHECK_THROWS((void)InteractionAssetMetadata::fromJson("talk", entry, steps));
    }
}
