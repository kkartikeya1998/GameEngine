#include "pokemon_rpg/ecs/graphics/MoveEffectSystem.h"

#include <string>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/render/RenderLayer.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/graphics/EffectPoseComponent.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::AnimationSet;
using engine::AssetDatabase;
using engine::EntityID;
using engine::Registry;
using engine::RenderLayer;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;

void MoveEffectSystem::update(Registry &registry, const AssetDatabase &assets)
{
    for (const EntityID id : registry.collect<WaveComponent>())
    {
        const WaveComponent &wave = *registry.get<WaveComponent>(id);
        if (registry.has<SpriteAssetComponent>(id) || !wave.move)
            continue;
        const std::string &effect = assets.get<MoveMetadata>(wave.move).effects.travel;
        const AnimationSet *set = effect.empty() ? nullptr : assets.find<AnimationSet>(effect);
        if (!set)
            continue;
        SpriteAssetComponent sprite{effect, RenderLayer::Characters, set->scale};
        // Half way to the front of its footprint: it covers whoever stands level
        // with it, and one who stands clearly in front covers it.
        sprite.sortOffset = wave.shape.size / 4.f;
        registry.add<SpriteAssetComponent>(id, sprite);
        registry.add<SpriteFrameComponent>(id); // AnimationSystem fills it in
        registry.add<AnimationComponent>(id, MoveEffects::kTravelClip);
        registry.add<EffectPoseComponent>(id, poseTowards(wave.dir, wave.z));
    }
}

} // namespace pokemon_rpg
