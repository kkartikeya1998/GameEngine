#include "engine/ecs/EntityFactory.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/AnimationComponent.h"
// Temporary engine->game includes, removed in step 5 (game-registered archetype builders).
#include "game/ecs/interaction/InteractableComponent.h"
#include "game/assets/metadata/InteractionAssetMetadata.h"
#include "engine/logging/Logger.h"

namespace EntityFactory
{
    Result<void, AssetError> populate(Registry &registry, const AssetDatabase &db, EntityID id,
                                      const std::string &archetypeId, float x, float y, RenderLayer layer)
    {
        LOG_DEBUG(std::format("Populating entity {} with archetype: {}", id.index, archetypeId));
        const ArchetypeDefinition *archetype = db.findArchetype(archetypeId);
        if (!archetype)
        {
            AssetError err{AssetErrorCode::UnknownId, archetypeId, "unknown archetype"};
            LOG_ERROR(std::format("EntityFactory: {}", err.toString()));
            return Result<void, AssetError>::Err(std::move(err));
        }

        registry.add<PositionComponent>(id, x, y);
        if (archetype->renderId)
        {
            const RenderAssetMetadata *render = db.findRender(*archetype->renderId);
            if (render)
            {
                registry.add<SpriteAssetComponent>(id, render->name, layer, render->RenderData.renderScale);
                registry.add<SpriteFrameComponent>(id, render->name,
                                                   render->RenderData.texturePath, render->RenderData.textureRect,
                                                   render->RenderData.sourceTileSize);
            }
            else
            {
                LOG_WARNING(std::format(
                    "EntityFactory: archetype '{}' references unknown render id '{}' — entity {} created without sprite components",
                    archetypeId, *archetype->renderId, id.index));
            }
        }

        if (archetype->collisionId)
        {
            const CollisionAssetMetadata *collision = db.findCollision(*archetype->collisionId);
            if (collision)
            {
                float scale = 1.f;
                if (archetype->renderId)
                {
                    if (const RenderAssetMetadata *render = db.findRender(*archetype->renderId))
                        scale = render->RenderData.renderScale;
                }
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

        if (archetype->interactionId)
        {
            const InteractionAssetMetadata *interaction = db.find<InteractionAssetMetadata>(*archetype->interactionId);
            if (interaction)
            {
                registry.add<InteractableComponent>(id, *archetype->interactionId);
            }
            else
            {
                LOG_WARNING(std::format(
                    "EntityFactory: archetype '{}' references unknown interaction id '{}' — entity {} created without an InteractableComponent",
                    archetypeId, *archetype->interactionId, id.index));
            }
        }

        if (archetype->animationId || archetype->pmdAnimationId)
        {
            registry.add<AnimationComponent>(id);
        }

        return Result<void, AssetError>::Ok();
    }
}