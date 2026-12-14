#include "game/content/metadata/StepRegistry.h"

#include <format>

#include "game/content/metadata/ItemMetadata.h"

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
    steps.add<BattleStep>(
        "battle",
        [](JsonReader &in)
        {
            BattleStep s;
            s.trainerId = in.required<std::string>("trainer");
            return s;
        },
        // Not linked: no asset kind holds trainers yet.
        [](const BattleStep &s, StepCheck &check)
        { check.expect(!s.trainerId.empty(), "trainer", "must not be empty"); });
    steps.add<WaitStep>(
        "wait",
        [](JsonReader &in)
        {
            WaitStep s;
            s.seconds = in.required<float>("seconds");
            return s;
        },
        [](const WaitStep &s, StepCheck &check) { check.expect(s.seconds > 0.f, "seconds", "must be > 0"); });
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
    return steps;
}
