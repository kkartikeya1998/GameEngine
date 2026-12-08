#include "game/ecs/factories/GameEntityFactory.h"

#include "engine/ecs/components/AnimationComponent.h"
#include "game/content/ArchetypeFields.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/ecs/interaction/InteractableComponent.h"

EntityFactory makeGameEntityFactory(const AssetDatabase &assets)
{
    EntityFactory factory(assets);

    // Both fields are checked at load (GameAssets::registerSections), so the
    // lookups here fail only for a database loaded without those checks.
    factory.addFieldBuilder(std::string(ArchetypeFields::kInteraction), [&assets](Registry &registry, EntityID id, const std::string &interactionId)
    {
        if (!assets.find<InteractionAssetMetadata>(interactionId))
            return false;
        registry.add<InteractableComponent>(id, interactionId);
        return true;
    });

    // AnimationSystem resolves the entity's clips in this PMD set
    // (PmdClipResolver), whatever its sprite id is.
    factory.addFieldBuilder(std::string(ArchetypeFields::kPmdAnimation),
                            [](Registry &registry, EntityID id, const std::string &pmdSetId)
    {
        AnimationComponent *animation = registry.get<AnimationComponent>(id);
        if (!animation)
            animation = &registry.add<AnimationComponent>(id);
        animation->clipSet = pmdSetId;
        return true;
    });

    return factory;
}
