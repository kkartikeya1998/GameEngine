// Tests for StepRegistry (pokemon_rpg/content/metadata/StepRegistry.h): step types
// keyed by their "type" string, the built-in parsers, the problems reading
// them reports, and a type added by a test (TestSteps.h).
#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>

#include "TestAssets.h"
#include "TestSteps.h"
#include "engine/utility/EngineExceptions.h"

namespace pokemon_rpg
{
using engine::AssetLoadException;
using engine::JsonReader;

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
            {"type": "battle"},
            {"type": "wait", "seconds": 0.5},
            {"type": "animation", "animation": "jump", "target": "self"},
            {"type": "grant_item", "item": "potion"}
        ]})",
                                 errors);
        CHECK(errors == Errors{});
        REQUIRE(steps.size() == 5);
        CHECK(as<DialogueStep>(steps[0]).text == "Hi.");
        CHECK(as<BattleStep>(steps[1]).won.empty()); // every outcome list is optional
        CHECK(as<BattleStep>(steps[1]).lost.empty());
        CHECK(as<BattleStep>(steps[1]).fled.empty());
        CHECK(as<BattleStep>(steps[1]).caught.empty());
        CHECK(as<WaitStep>(steps[2]).seconds == 0.5f);
        CHECK(as<AnimationStep>(steps[3]).animationId == "jump");
        CHECK(as<AnimationStep>(steps[3]).targetEntity == "self");
        CHECK(steps[4]->type == "grant_item");
        CHECK(as<GrantItemStep>(steps[4]).itemId == "potion");
        CHECK(as<GrantItemStep>(steps[4]).quantity == 1); // the default
    }

    TEST_CASE("alert waits 1 s by default, or its seconds (above 0: GameAssetsTests' badValues)")
    {
        Errors errors;
        const auto steps = parse(R"({"steps": [{"type": "alert"}, {"type": "alert", "seconds": 0.25}]})", errors);
        CHECK(errors == Errors{});
        REQUIRE(steps.size() == 2);
        CHECK(as<AlertStep>(steps[0]).seconds == 1.f);
        CHECK(as<AlertStep>(steps[1]).seconds == 0.25f);
    }

    TEST_CASE("battle reads its won, lost, fled and caught lists, and trainer is an unknown key")
    {
        Errors errors;
        const auto steps = parse(R"({"steps": [
            {"type": "battle",
             "won": [{"type": "dialogue", "text": "Won."}, {"type": "grant_item", "item": "potion"}],
             "lost": [{"type": "dialogue", "text": "Lost."}],
             "fled": [],
             "caught": [{"type": "dialogue", "text": "Caught."}]},
            {"type": "battle", "trainer": "oak", "won": [{"type": "dance"}]}
        ]})",
                                 errors);
        CHECK(errors == Errors{"steps[1].won[0].type: unknown step type 'dance'", "steps[1].trainer: unknown key"});
        REQUIRE(steps.size() == 1);
        const auto &battle = as<BattleStep>(steps[0]);
        REQUIRE(battle.won.size() == 2);
        CHECK(as<DialogueStep>(battle.won[0]).text == "Won.");
        CHECK(as<GrantItemStep>(battle.won[1]).itemId == "potion");
        REQUIRE(battle.lost.size() == 1);
        CHECK(as<DialogueStep>(battle.lost[0]).text == "Lost.");
        CHECK(battle.fled.empty());
        REQUIRE(battle.caught.size() == 1);
        CHECK(as<DialogueStep>(battle.caught[0]).text == "Caught.");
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

    TEST_CASE("take_item, choice and if parse, with their branches as step lists")
    {
        Errors errors;
        const auto steps = parse(R"({"steps": [
            {"type": "take_item", "item": "potion", "quantity": 2},
            {"type": "choice", "text": "Trade?", "options": [
                {"label": "Yes", "steps": [{"type": "dialogue", "text": "Deal."}]},
                {"label": "No", "steps": []}
            ]},
            {"type": "if", "hasItem": {"item": "potion"},
             "then": [{"type": "grant_item", "item": "ball"}, {"type": "wait", "seconds": 1}]}
        ]})",
                                 errors);
        CHECK(errors == Errors{});
        REQUIRE(steps.size() == 3);
        CHECK(as<TakeItemStep>(steps[0]).itemId == "potion");
        CHECK(as<TakeItemStep>(steps[0]).quantity == 2);

        const auto &choice = as<ChoiceStep>(steps[1]);
        CHECK(choice.text == "Trade?");
        REQUIRE(choice.options.size() == 2);
        CHECK(choice.options[0].label == "Yes");
        REQUIRE(choice.options[0].steps.size() == 1);
        CHECK(as<DialogueStep>(choice.options[0].steps[0]).text == "Deal.");
        CHECK(choice.options[1].label == "No");
        CHECK(choice.options[1].steps.empty());

        const auto &branch = as<IfStep>(steps[2]);
        const auto *hasItem = std::get_if<HasItemCondition>(&branch.condition);
        REQUIRE(hasItem != nullptr);
        CHECK(hasItem->itemId == "potion");
        CHECK(hasItem->quantity == 1); // the default
        REQUIRE(branch.thenSteps.size() == 2);
        CHECK(branch.thenSteps[1]->type == "wait");
        CHECK(branch.elseSteps.empty()); // "else" is optional
    }

    TEST_CASE("an if asks beaten, true or false, inside a branch too")
    {
        Errors errors;
        const auto steps = parse(R"({"steps": [
            {"type": "if", "beaten": true,
             "then": [{"type": "dialogue", "text": "Beaten."}],
             "else": [{"type": "if", "beaten": false, "then": [{"type": "battle"}]}]}
        ]})",
                                 errors);
        CHECK(errors == Errors{});
        REQUIRE(steps.size() == 1);
        const auto &outer = as<IfStep>(steps[0]);
        const auto *beaten = std::get_if<BeatenCondition>(&outer.condition);
        REQUIRE(beaten != nullptr);
        CHECK(beaten->beaten);
        CHECK(outer.thenSteps.size() == 1);
        REQUIRE(outer.elseSteps.size() == 1);
        const auto &inner = as<IfStep>(outer.elseSteps[0]);
        const auto *notBeaten = std::get_if<BeatenCondition>(&inner.condition);
        REQUIRE(notBeaten != nullptr);
        CHECK_FALSE(notBeaten->beaten);
    }

    TEST_CASE("an if with beaten and hasItem, or a beaten that isn't true or false, is an error")
    {
        Errors errors;
        const auto steps = parse(R"({"steps": [
            {"type": "if", "beaten": true, "hasItem": {"item": "potion"}, "then": [{"type": "battle"}]},
            {"type": "if", "beaten": "yes", "then": [{"type": "battle"}]},
            {"type": "choice", "text": "Q", "options": [
                {"label": "A", "steps": [{"type": "if", "beaten": 1, "then": [{"type": "battle"}]}]},
                {"label": "B", "steps": []}
            ]}
        ]})",
                                 errors);
        CHECK(steps.empty());
        REQUIRE(errors.size() == 3);
        CHECK(errors[0] == "steps[0].beaten: an \"if\" has one condition, not \"hasItem\" too");
        CHECK(errors[1].starts_with("steps[1].beaten: expected true or false"));
        CHECK(errors[2].starts_with("steps[2].options[0].steps[0].beaten: expected true or false"));
    }

    TEST_CASE("a problem inside a branch is reported at its nested path")
    {
        Errors errors;
        const auto steps = parse(R"({"steps": [
            {"type": "choice", "text": "Q", "options": [
                {"label": "A", "steps": [{"type": "dance"}]},
                {"label": "B", "steps": [{"type": "wait"}]}
            ]},
            {"type": "if", "hasItem": {"item": "potion", "qty": 1}, "then": [{"type": "dialogue"}]},
            {"type": "if", "then": [], "hasMoney": 3}
        ]})",
                                 errors);
        CHECK(steps.empty());
        CHECK(errors == Errors{"steps[0].options[0].steps[0].type: unknown step type 'dance'",
                               "steps[0].options[1].steps[0].seconds: required key is missing",
                               "steps[1].hasItem.qty: unknown key",
                               "steps[1].then[0].text: required key is missing",
                               "steps[2].hasItem: required key is missing",
                               "steps[2].hasMoney: unknown key"});
    }

    TEST_CASE("branches are checked when the database loads, at their nested paths")
    {
        std::string error;
        try
        {
            (void)TestAssets::makeAssets({"scripts", "broken/branches"});
        }
        catch (const AssetLoadException &e)
        {
            error = e.what();
        }
        const std::string file = "badBranches.interaction.json: ";
        for (const char *expected : {"steps[0].text: must not be empty",
                                     "steps[0].options: needs 2 to 4 options (got 1)",
                                     "steps[0].options[0].label: must not be empty",
                                     "steps[0].options[0].steps[0].item: unknown Item 'nope'",
                                     "steps[1].hasItem.item: unknown Item 'nope'",
                                     "steps[1].hasItem.quantity: must be >= 1 (got 0)",
                                     "steps[1].then: needs at least one step",
                                     "steps[1].else[0].options[0].steps[0].quantity: must be >= 1 (got 0)",
                                     "steps[2].then: needs at least one step"})
        {
            CAPTURE(expected);
            CHECK(error.find(file + expected) != std::string::npos);
        }
        CHECK(error.find("steps[2].hasItem") == std::string::npos); // it asks "beaten": no item to check
    }

    TEST_CASE("a test's step type is read inside a branch too")
    {
        Errors errors;
        const nlohmann::json json = nlohmann::json::parse(
            R"({"steps": [{"type": "if", "hasItem": {"item": "potion"}, "then": [{"type": "count", "n": 2}]}]})");
        JsonReader in(json, "", errors);
        const auto steps = TestSteps::registry().parseList(in);
        CHECK(errors == Errors{});
        REQUIRE(steps.size() == 1);
        CHECK(as<TestSteps::CountStep>(as<IfStep>(steps[0]).thenSteps[0]).n == 2);
    }

    TEST_CASE("types() pairs each type name with the C++ type it was added with, in name order")
    {
        using Named = std::pair<std::string, std::type_index>;
        const std::vector<Named> types = TestSteps::registry().types();
        REQUIRE(types.size() == 11); // the 9 built-in steps, "count" and "signal"
        CHECK(types.front() == Named{"alert", typeid(AlertStep)});
        bool sawCount = false;
        bool sawDialogue = false;
        for (std::size_t i = 0; i < types.size(); ++i)
        {
            if (i > 0)
                CHECK(types[i - 1].first < types[i].first);
            sawCount = sawCount || types[i] == Named{"count", typeid(TestSteps::CountStep)};
            sawDialogue = sawDialogue || types[i] == Named{"dialogue", typeid(DialogueStep)};
        }
        CHECK(sawCount);
        CHECK(sawDialogue);
    }
}

} // namespace pokemon_rpg
