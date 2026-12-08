#pragma once
#include <string>
#include <vector>
#include "engine/assets/metadata/AssetMetadataName.h"
#include "engine/assets/ValidationContext.h"
#include "external/json.hpp"

enum class InteractionStepType { Dialogue, Animation, Battle, Wait, GrantItem };

struct InteractionStepData {
    InteractionStepType type;
    std::string text;         // Dialogue
    std::string animationId;  // Animation
    std::string targetEntity; // Animation: "self" or an entity tag
    std::string trainerId;    // Battle
    float waitSeconds = 0.f;  // Wait
    std::string itemId;       // GrantItem
    int quantity = 1;         // GrantItem
};

struct InteractionAssetMetadata : public AssetMetadataName {
    std::vector<InteractionStepData> steps;
    static InteractionAssetMetadata fromJson(const std::string& id, const nlohmann::json& entry);
    // Each step has its type's required fields: dialogue text, animation
    // animationId, battle trainerId, wait waitSeconds > 0, grant_item itemId and
    // quantity >= 1, and a grant_item itemId names an Item (link phase).
    // animationId and trainerId are not checked: no section holds them yet.
    static void validate(const InteractionAssetMetadata& meta, ValidationContext& ctx);
};