#include "game/content/metadata/StepRegistry.h"

#include <stdexcept>

#include "game/content/metadata/ItemMetadata.h"

std::shared_ptr<const InteractionStep> StepRegistry::parse(const nlohmann::json &step) const
{
    const std::string type = step.at("type").get<std::string>();
    const auto it = entries_.find(type);
    if (it == entries_.end())
        throw std::runtime_error("InteractionAssetMetadata: unknown step type: " + type);
    return it->second.parse(step);
}

void StepRegistry::validate(const InteractionStep &step, std::size_t index, ValidationContext &ctx) const
{
    const auto it = entries_.find(step.type);
    if (it == entries_.end() || !it->second.validate)
        return; // parse() made every step, so the type is known
    StepCheck check(ctx, index, step.type);
    it->second.validate(step, check);
}

void StepRegistry::insert(std::string type, Entry entry)
{
    if (contains(type))
        throw std::logic_error("StepRegistry: step type '" + type + "' added twice");
    entries_.emplace(std::move(type), std::move(entry));
}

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
