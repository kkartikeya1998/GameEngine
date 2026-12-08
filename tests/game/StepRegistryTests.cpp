// Tests for StepRegistry (game/content/metadata/StepRegistry.h): step types
// keyed by their "type" string, the built-in parsers, unknown types, and the
// "step <i> (<type>)" wording of step validators, including a type added by a
// test (TestSteps.h).
#include <doctest/doctest.h>

#include <memory>
#include <stdexcept>
#include <string>

#include "TestAssets.h"
#include "TestSteps.h"
#include "engine/utility/EngineExceptions.h"

namespace
{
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
        const StepRegistry steps = StepRegistry::withBuiltinSteps();
        CHECK(as<DialogueStep>(steps.parse({{"type", "dialogue"}, {"text", "Hi."}})).text == "Hi.");
        CHECK(as<BattleStep>(steps.parse({{"type", "battle"}, {"trainerId", "oak"}})).trainerId == "oak");
        CHECK(as<WaitStep>(steps.parse({{"type", "wait"}, {"waitSeconds", 0.5}})).seconds == 0.5f);
        const auto anim = steps.parse({{"type", "animation"}, {"animationId", "jump"}, {"targetEntity", "self"}});
        CHECK(as<AnimationStep>(anim).animationId == "jump");
        CHECK(as<AnimationStep>(anim).targetEntity == "self");

        const auto grant = steps.parse({{"type", "grant_item"}, {"itemId", "potion"}});
        CHECK(grant->type == "grant_item");
        CHECK(as<GrantItemStep>(grant).itemId == "potion");
        CHECK(as<GrantItemStep>(grant).quantity == 1); // the default
    }

    TEST_CASE("an unknown type throws, naming it")
    {
        const StepRegistry steps = StepRegistry::withBuiltinSteps();
        CHECK_FALSE(steps.contains("dance"));
        CHECK_THROWS_WITH_AS(steps.parse({{"type", "dance"}}), "InteractionAssetMetadata: unknown step type: dance",
                             std::runtime_error);
    }

    TEST_CASE("a type cannot be added twice")
    {
        StepRegistry steps = StepRegistry::withBuiltinSteps();
        CHECK_THROWS_AS(steps.add<DialogueStep>("dialogue", [](const nlohmann::json &) { return DialogueStep{}; }),
                        std::logic_error);
    }

    TEST_CASE("a validator reports through StepCheck as step <index> (<type>)")
    {
        const StepRegistry steps = TestSteps::registry();
        ValidationContext ctx("f.json", "Interaction", "x");
        steps.validate(*steps.parse({{"type", "count"}, {"n", 0}}), 3, ctx);
        steps.validate(*steps.parse({{"type", "signal"}}), 4, ctx); // no validator: nothing to report
        REQUIRE(ctx.errors().size() == 1);
        CHECK(ctx.errors()[0].ends_with("x: Interaction: step 3 (count): n must be >= 1"));
    }

    TEST_CASE("a step type added by a test is checked when the database loads")
    {
        std::string error;
        try
        {
            (void)TestAssets::makeAssets({"broken/custom_steps.json"}, TestSteps::registry());
        }
        catch (const AssetLoadException &e)
        {
            error = e.what();
        }
        CHECK(error.ends_with("badCount: Interaction: step 1 (count): n must be >= 1"));
        CHECK_THROWS_AS((void)TestAssets::makeAssets({"custom_steps.json"}), AssetLoadException); // built-ins only
    }
}
