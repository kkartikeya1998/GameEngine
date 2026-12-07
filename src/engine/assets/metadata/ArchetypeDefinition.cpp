#include "engine/assets/metadata/ArchetypeDefinition.h"

ArchetypeDefinition ArchetypeDefinition::fromJson(const std::string& id, const nlohmann::json& entry)
{
    ArchetypeDefinition def;
    def.name = id;
    if (entry.contains("render"))    def.renderId    = entry["render"].get<std::string>();
    if (entry.contains("collision")) def.collisionId = entry["collision"].get<std::string>();
    if (entry.contains("animation")) def.animationId = entry["animation"].get<std::string>();
    if (entry.contains("pmdAnimation")) def.pmdAnimationId = entry["pmdAnimation"].get<std::string>();
    if (entry.contains("interaction")) def.interactionId = entry.at("interaction").get<std::string>();
    return def;
}