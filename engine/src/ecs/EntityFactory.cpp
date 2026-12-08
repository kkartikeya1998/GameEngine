#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/AnimationComponent.h"
#include <algorithm>
#include "engine/logging/Logger.h"

void EntityFactory::addFieldBuilder(std::string field, FieldBuilder build)
{
    fieldBuilders_.push_back(FieldEntry{std::move(field), std::move(build)});
}

Result<void, AssetError> EntityFactory::populate(Registry &registry, EntityID id, const std::string &archetypeId,
                                                 float x, float y, RenderLayer layer) const
{
    LOG_DEBUG(std::format("Populating entity {} with archetype: {}", id.index, archetypeId));
    const ArchetypeDefinition *archetype = db_.findArchetype(archetypeId);
    if (!archetype)
    {
        AssetError err{AssetErrorCode::UnknownId, archetypeId, "unknown archetype"};
        LOG_ERROR(std::format("EntityFactory: {}", err.toString()));
        return Result<void, AssetError>::Err(std::move(err));
    }

    registry.add<PositionComponent>(id, x, y);

    const RenderAssetMetadata *render = archetype->renderId ? db_.findRender(*archetype->renderId) : nullptr;
    if (render)
    {
        registry.add<SpriteAssetComponent>(id, render->name, layer, render->RenderData.renderScale);
        registry.add<SpriteFrameComponent>(id, render->name,
                                           render->RenderData.texturePath, render->RenderData.textureRect,
                                           render->RenderData.sourceTileSize);
    }
    else if (archetype->renderId)
    {
        LOG_WARNING(std::format(
            "EntityFactory: archetype '{}' references unknown render id '{}' — entity {} created without sprite components",
            archetypeId, *archetype->renderId, id.index));
    }

    if (archetype->collisionId)
    {
        if (const CollisionAssetMetadata *collision = db_.findCollision(*archetype->collisionId))
        {
            const float scale = render ? render->RenderData.renderScale : 1.f;
            registry.add<CollisionComponent>(id,
                                             collision->data.offsetX * scale, collision->data.offsetY * scale,
                                             collision->data.width * scale, collision->data.height * scale,
                                             collision->data.solid);
        }
        else
        {
            LOG_WARNING(std::format(
                "EntityFactory: archetype '{}' references unknown collision id '{}' — entity {} created without a CollisionComponent",
                archetypeId, *archetype->collisionId, id.index));
        }
    }

    if (archetype->animationId)
        registry.add<AnimationComponent>(id).clipSet = *archetype->animationId;

    for (const FieldEntry &entry : fieldBuilders_)
    {
        const std::string *value = archetype->field(entry.field);
        if (value && !entry.build(registry, id, *value))
        {
            LOG_WARNING(std::format(
                "EntityFactory: archetype '{}' references unknown {} id '{}' — entity {} created without that component",
                archetypeId, entry.field, *value, id.index));
        }
    }

    for (const auto &[field, value] : archetype->fields)
    {
        const bool handled = std::ranges::any_of(fieldBuilders_, [&field](const FieldEntry &entry)
                                                 { return entry.field == field; });
        if (!handled)
            LOG_TRACE(std::format("EntityFactory: archetype '{}' field '{}' has no builder — ignored", archetypeId, field));
    }

    return Result<void, AssetError>::Ok();
}
