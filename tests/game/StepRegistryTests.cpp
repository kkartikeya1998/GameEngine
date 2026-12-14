// Tests for StepRegistry (game/content/metadata/StepRegistry.h): step types
// keyed by their "type" string, the built-in parsers, the problems reading
// them reports, and a type added by a test (TestSteps.h).
#include <doctest/doctest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "TestAssets.h"
#include "TestSteps.h"
#include "engine/utility/EngineExceptions.h"

namespace
{
    using Errors = std::vector<std::string>;

    StepRegistry::List parse(const char *file, Errors &errors)
    {
        const nlohmann::json json = nlohmann::json::parse(file);
        JsonReader in(json, "", errors);
        return StepRegistry::withBuiltinSteps().parseList(in);
    }

    template <typename T>
    const T &as(const std::shared_ptr<const InteractionStep> &step)
    {
        const T *typed = dynamic_cast<const T *>(step.get());
        REQUIRE(typed != nullptr);
        return *typed;
    }
}

TEST_SUITE("StepRegistry")
{
    TEST_CASE("the built-in types parse into their step structs and remember their type string")
    {
        Errors errors;
        const auto steps = parse(R"({"steps": [
            {"type": "dialogue", "text": "Hi."},
            {"type": "battle", "trainer": "oak"},
            {"type": "wait", "seconds": 0.5},
            {"type": "animation", "animation": "jump", "target": "self"},
            {"type": "grant_item", "item": "potion"}
        ]})",
                                 errors);
        CHECK(errors == Errors{});
        REQUIRE(steps.size() == 5);
        CHECK(as<DialogueStep>(steps[0]).text == "Hi.");
        CHECK(as<BattleStep>(steps[1]).trainerId == "oak");
        CHECK(as<WaitStep>(steps[2]).seconds == 0.5f);
        CHECK(as<AnimationStep>(steps[3]).animationId == "jump");
        CHECK(as<AnimationStep>(steps[3]).targetEntity == "self");
        CHECK(steps[4]->type == "grant_item");
        CHECK(as<GrantItemStep>(steps[4]).itemId == "potion");
        CHECK(as<GrantItemStep>(steps[4]).quantity == 1); // the default
    }

    TEST_CASE("an unknown type is one error, and the old key names are unknown keys")
    {
        CHECK_FALSE(StepRegistry::withBuiltinSteps().contains("dance"));
        Errors errors;
        const auto steps = parse(R"({"steps": [{"type": "dance", "song": "waltz"},
                                               {"type": "wait", "waitSeconds": 1}]})",
                                 errors);
        CHECK(steps.empty());
        CHECK(errors == Errors{"steps[0].type: unknown step type 'dance'", "steps[1].seconds: required key is missing",
                               "steps[1].waitSeconds: unknown key"});
    }

    TEST_CASE("a type cannot be added twice")
    {
        StepRegistry steps = StepRegistry::withBuiltinSteps();
        CHECK_THROWS_AS(steps.add<DialogueStep>("dialogue", [](JsonReader &) { return DialogueStep{}; }),
                        std::logic_error);
    }

    TEST_CASE("a step type added by a test is checked when the database loads")
    {
        std::string error;
        try
        {
            (void)TestAssets::makeAssets({"broken/custom_steps"}, TestSteps::registry());
        }
        catch (const AssetLoadException &e)
        {
            error = e.what();
        }
        CHECK(error.ends_with("badCount.interaction.json: steps[1].n: must be >= 1"));
        CHECK_THROWS_AS((void)TestAssets::makeAssets({"custom_steps"}), AssetLoadException); // built-ins only
    }
}
