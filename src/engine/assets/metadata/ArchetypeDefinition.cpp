#include "engine/assets/metadata/ArchetypeDefinition.h"
#include "engine/logging/Logger.h"

ArchetypeDefinition ArchetypeDefinition::fromJson(const std::string& id, const nlohmann::json& entry)
{
    ArchetypeDefinition def;
    def.name = id;
    for (auto it = entry.begin(); it != entry.end(); ++it)
    {
        const std::string& key = it.key();
        if (!it->is_string())
        {
            if (key == "render" || key == "collision" || key == "animation")
                LOG_WARNING(std::format("ArchetypeDefinition '{}': field '{}' is not a string — ignored", id, key));
            else
                LOG_DEBUG(std::format("ArchetypeDefinition '{}': ignoring non-string field '{}'", id, key));
            continue;
        }
        std::string value = it->get<std::string>();
        if (key == "render")         def.renderId    = std::move(value);
        else if (key == "collision") def.collisionId = std::move(value);
        else if (key == "animation") def.animationId = std::move(value);
        else                         def.fields.emplace(key, std::move(value));
    }
    return def;
}
