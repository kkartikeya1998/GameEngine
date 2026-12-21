#include "pokemon_rpg/content/metadata/StepRegistry.h"

#include <cstddef>
#include <format>
#include <string>
#include <utility>
#include <variant>

#include "pokemon_rpg/content/metadata/ItemMetadata.h"

namespace pokemon_rpg
{
using engine::JsonReader;

StepRegistry StepRegistry::withBuiltinSteps()
{
    StepRegistry steps;
    steps.add<DialogueStep>(
        "dialogue",
        [](JsonReader &in)
        {
            DialogueStep s;
            s.text = in.required<std::string>("text");
            return s;
        },
        [](const DialogueStep &s, StepCheck &check) { check.expect(!s.text.empty(), "text", "must not be empty"); });
    steps.add<AnimationStep>(
        "animation",
        [](JsonReader &in)
        {
            AnimationStep s;
            s.animationId = in.required<std::string>("animation");
            s.targetEntity = in.optional("target", std::string());
            return s;
        },
        // Not linked: no asset kind holds script animations yet.
        [](const AnimationStep &s, StepCheck &check)
        { check.expect(!s.animationId.empty(), "animation", "must not be empty"); });
    steps.addNested<BattleStep>(
        "battle",
        [](JsonReader &in, const TypeRegistry<InteractionStep> &registry)
        {
            BattleStep s;
            for (auto [key, list] : {std::pair{"won", &s.won}, std::pair{"lost", &s.lost}, std::pair{"fled", &s.fled},
                                     std::pair{"caught", &s.caught}})
                if (in.contains(key))
                    *list = registry.parseList(in, key);
            return s;
        },
        // The opponent is the interaction's target, known only when it runs.
        [](const BattleStep &s, StepCheck &check, const TypeRegistry<InteractionStep> &registry)
        {
            registry.validateList(s.won, check.at("won"));
            registry.validateList(s.lost, check.at("lost"));
            registry.validateList(s.fled, check.at("fled"));
            registry.validateList(s.caught, check.at("caught"));
        });
    steps.add<WaitStep>(
        "wait",
        [](JsonReader &in)
        {
            WaitStep s;
            s.seconds = in.required<float>("seconds");
            return s;
        },
        [](const WaitStep &s, StepCheck &check) { check.expect(s.seconds > 0.f, "seconds", "must be > 0"); });
    steps.add<AlertStep>(
        "alert",
        [](JsonReader &in)
        {
            AlertStep s;
            s.seconds = in.optional("seconds", 1.f);
            return s;
        },
        [](const AlertStep &s, StepCheck &check) { check.expect(s.seconds > 0.f, "seconds", "must be > 0"); });
    steps.add<GrantItemStep>(
        "grant_item",
        [](JsonReader &in)
        {
            GrantItemStep s;
            s.itemId = in.required<std::string>("item");
            s.quantity = in.optional("quantity", 1);
            return s;
        },
        [](const GrantItemStep &s, StepCheck &check)
        {
            check.require<ItemMetadata>(s.itemId, "item");
            check.expect(s.quantity >= 1, "quantity", std::format("must be >= 1 (got {})", s.quantity));
        });
    steps.add<TakeItemStep>(
        "take_item",
        [](JsonReader &in)
        {
            TakeItemStep s;
            s.itemId = in.required<std::string>("item");
            s.quantity = in.optional("quantity", 1);
            return s;
        },
        [](const TakeItemStep &s, StepCheck &check)
        {
            check.require<ItemMetadata>(s.itemId, "item");
            check.expect(s.quantity >= 1, "quantity", std::format("must be >= 1 (got {})", s.quantity));
        });
    steps.addNested<ChoiceStep>(
        "choice",
        [](JsonReader &in, const TypeRegistry<InteractionStep> &registry)
        {
            ChoiceStep s;
            s.text = in.required<std::string>("text");
            in.forEachObject("options",
                             [&](JsonReader &option)
                             {
                                 ChoiceStep::Option o;
                                 o.label = option.required<std::string>("label");
                                 o.steps = registry.parseList(option, "steps");
                                 s.options.push_back(std::move(o));
                             });
            return s;
        },
        [](const ChoiceStep &s, StepCheck &check, const TypeRegistry<InteractionStep> &registry)
        {
            check.expect(!s.text.empty(), "text", "must not be empty");
            check.expect(s.options.size() >= kMinChoiceOptions && s.options.size() <= kMaxChoiceOptions, "options",
                         std::format("needs {} to {} options (got {})", kMinChoiceOptions, kMaxChoiceOptions,
                                     s.options.size()));
            for (std::size_t i = 0; i < s.options.size(); ++i)
            {
                const std::string option = std::format("options[{}]", i);
                check.expect(!s.options[i].label.empty(), option + ".label", "must not be empty");
                registry.validateList(s.options[i].steps, check.at(option + ".steps"));
            }
        });
    steps.addNested<IfStep>(
        "if",
        [](JsonReader &in, const TypeRegistry<InteractionStep> &registry)
        {
            IfStep s;
            const bool beaten = in.contains("beaten");
            if (beaten)
                s.condition = BeatenCondition{in.required<bool>("beaten")};
            if (beaten && in.contains("hasItem"))
                in.error("beaten", "an \"if\" has one condition, not \"hasItem\" too");
            if (!beaten || in.contains("hasItem")) // without any condition, "hasItem" is the missing key
            {
                HasItemCondition hasItem;
                JsonReader item = in.child("hasItem");
                hasItem.itemId = item.required<std::string>("item");
                hasItem.quantity = item.optional("quantity", 1);
                item.finish();
                s.condition = std::move(hasItem);
            }
            s.thenSteps = registry.parseList(in, "then");
            if (in.contains("else"))
                s.elseSteps = registry.parseList(in, "else");
            return s;
        },
        [](const IfStep &s, StepCheck &check, const TypeRegistry<InteractionStep> &registry)
        {
            if (const auto *hasItem = std::get_if<HasItemCondition>(&s.condition))
            {
                check.require<ItemMetadata>(hasItem->itemId, "hasItem.item");
                check.expect(hasItem->quantity >= 1, "hasItem.quantity",
                             std::format("must be >= 1 (got {})", hasItem->quantity));
            }
            check.expect(!s.thenSteps.empty(), "then", "needs at least one step");
            registry.validateList(s.thenSteps, check.at("then"));
            registry.validateList(s.elseSteps, check.at("else"));
        });
    return steps;
}

} // namespace pokemon_rpg
