#include "game/ecs/factories/GameEntityFactory.h"

#include "engine/ecs/components/AnimationComponent.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/ecs/interaction/InteractableComponent.h"

EntityFactory makeGameEntityFactory(const AssetDatabase &assets)
{
    EntityFactory factory(assets);

    factory.addFieldBuilder("interaction", [&assets](Registry &registry, EntityID id, const std::string &interactionId)
    {
        if (!assets.find<InteractionAssetMetadata>(interactionId))
            return false;
        registry.add<InteractableComponent>(id, interactionId);
        return true;
    });

    // The PMD set id is not stored: AnimationSystem resolves clips by the
    // sprite's asset id. The field only marks the entity as animated.
    factory.addFieldBuilder("pmdAnimation", [](Registry &registry, EntityID id, const std::string &)
    {
        if (!registry.has<AnimationComponent>(id))
            registry.add<AnimationComponent>(id);
        return true;
    });

    return factory;
}
