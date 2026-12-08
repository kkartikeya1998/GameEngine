#include "game/content/metadata/StepRegistry.h"

#include "game/content/metadata/ItemMetadata.h"

StepRegistry StepRegistry::withBuiltinSteps()
{
    StepRegistry steps;
    steps.add<DialogueStep>(
        "dialogue",
        [](const nlohmann::json &j)
        {
            DialogueStep s;
            s.text = j.value("text", "");
            return s;
        },
        [](const DialogueStep &s, StepCheck &check) { check.expect(!s.text.empty(), "text is required"); });
    steps.add<AnimationStep>(
        "animation",
        [](const nlohmann::json &j)
        {
            AnimationStep s;
            s.animationId = j.value("animationId", "");
            s.targetEntity = j.value("targetEntity", "");
            return s;
        },
        // animationId isn't linked: no section holds script animations yet.
        [](const AnimationStep &s, StepCheck &check)
        { check.expect(!s.animationId.empty(), "animationId is required"); });
    steps.add<BattleStep>(
        "battle",
        [](const nlohmann::json &j)
        {
            BattleStep s;
            s.trainerId = j.value("trainerId", "");
            return s;
        },
        // trainerId isn't linked: no section holds trainers yet.
        [](const BattleStep &s, StepCheck &check) { check.expect(!s.trainerId.empty(), "trainerId is required"); });
    steps.add<WaitStep>(
        "wait",
        [](const nlohmann::json &j)
        {
            WaitStep s;
            s.seconds = j.value("waitSeconds", 0.f);
            return s;
        },
        [](const WaitStep &s, StepCheck &check)
        { check.expect(s.seconds > 0.f, "waitSeconds must be > 0"); }); // also rejects NaN
    steps.add<GrantItemStep>(
        "grant_item",
        [](const nlohmann::json &j)
        {
            GrantItemStep s;
            s.itemId = j.value("itemId", "");
            s.quantity = j.value("quantity", 1);
            return s;
        },
        [](const GrantItemStep &s, StepCheck &check)
        {
            check.expect(!s.itemId.empty(), "itemId is required");
            if (!s.itemId.empty())
                check.require<ItemMetadata>(s.itemId, "itemId");
            check.expect(s.quantity >= 1, "quantity must be >= 1");
        });
    return steps;
}
