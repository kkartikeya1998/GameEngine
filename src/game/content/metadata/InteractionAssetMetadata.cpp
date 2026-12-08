#include "game/content/metadata/InteractionAssetMetadata.h"

#include <cstddef>
#include <format>
#include <stdexcept>

#include "game/content/metadata/ItemMetadata.h"

namespace
{
    InteractionStepType parseType(const std::string &s)
    {
        if (s == "dialogue")
            return InteractionStepType::Dialogue;
        if (s == "animation")
            return InteractionStepType::Animation;
        if (s == "battle")
            return InteractionStepType::Battle;
        if (s == "wait")
            return InteractionStepType::Wait;
        if(s == "grant_item")
            return InteractionStepType::GrantItem;
        throw std::runtime_error("InteractionAssetMetadata: unknown step type: " + s);
    }
}

InteractionAssetMetadata InteractionAssetMetadata::fromJson(const std::string &id, const nlohmann::json &entry)
{
    InteractionAssetMetadata meta;
    meta.name = id;
    for (const auto &stepJson : entry.at("steps"))
    {
        InteractionStepData step;
        step.type = parseType(stepJson.at("type").get<std::string>());
        step.text = stepJson.value("text", "");
        step.animationId = stepJson.value("animationId", "");
        step.targetEntity = stepJson.value("targetEntity", "");
        step.trainerId = stepJson.value("trainerId", "");
        step.waitSeconds = stepJson.value("waitSeconds", 0.f);
        if (step.type == InteractionStepType::GrantItem)
        {
            step.type = InteractionStepType::GrantItem;
            step.itemId = stepJson.value("itemId", "");
            step.quantity = stepJson.value("quantity", 1);
        }
        meta.steps.push_back(std::move(step));
    }
    return meta;
}

void InteractionAssetMetadata::validate(const InteractionAssetMetadata &meta, ValidationContext &ctx)
{
    for (std::size_t i = 0; i < meta.steps.size(); ++i)
    {
        const InteractionStepData &step = meta.steps[i];
        auto require = [&](bool ok, const char *type, const char *what)
        {
            if (!ok)
                ctx.error(std::format("step {} ({}): {}", i, type, what));
        };
        switch (step.type)
        {
        case InteractionStepType::Dialogue:
            require(!step.text.empty(), "dialogue", "text is required");
            break;
        case InteractionStepType::Animation:
            require(!step.animationId.empty(), "animation", "animationId is required");
            break;
        case InteractionStepType::Battle:
            require(!step.trainerId.empty(), "battle", "trainerId is required");
            break;
        case InteractionStepType::Wait:
            require(step.waitSeconds > 0.f, "wait", "waitSeconds must be > 0"); // also rejects NaN
            break;
        case InteractionStepType::GrantItem:
            require(!step.itemId.empty(), "grant_item", "itemId is required");
            if (!step.itemId.empty())
                (void)ctx.require<ItemMetadata>(step.itemId, std::format("steps[{}].itemId", i));
            require(step.quantity >= 1, "grant_item", "quantity must be >= 1");
            break;
        }
    }
}
