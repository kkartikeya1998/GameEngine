#include "pokemon_rpg/ecs/graphics/FaintEffect.h"

#include <optional>
#include <string>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/animation/MovementAnimationSystem.h"
#include "pokemon_rpg/ecs/graphics/OneShotEffect.h"
#include "pokemon_rpg/ecs/graphics/Picture.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::AnimationComponent;
using engine::AnimationSet;
using engine::AssetDatabase;
using engine::EntityID;
using engine::Registry;
using engine::SpriteAssetComponent;

namespace
{
    // The clip it faints with; none if its set has neither.
    std::optional<AnimationComponent> clipOf(const Registry &registry, const AssetDatabase &assets, EntityID id)
    {
        const auto *animation = registry.get<AnimationComponent>(id);
        if (!animation)
            return std::nullopt;
        const std::string &name =
            animation->clipSet.empty() ? registry.get<SpriteAssetComponent>(id)->assetId : animation->clipSet;
        const AnimationSet *set = assets.find<AnimationSet>(name);
        if (!set)
            return std::nullopt;
        for (const char *clip : {MovementAnimationSystem::kHurtClip, "idle"})
            if (set->clips.contains(clip))
            {
                AnimationComponent faint{clip};
                faint.clipSet = animation->clipSet;
                return faint;
            }
        return std::nullopt;
    }
}

float FaintEffect::seconds(const BattleConfig &config)
{
    return config.hurtTime + 2.f * static_cast<float>(kBlinks) * config.faintBlink;
}

EntityID FaintEffect::spawn(Registry &registry, const AssetDatabase &assets, EntityID fainted,
                            const BattleConfig &config)
{
    const EntityID id = Picture::of(registry, fainted); // its frame stays until AnimationSystem runs
    if (id == engine::NullEntity)
        return id;
    const AABB footprint = Picture::footprintOf(registry, fainted);
    const std::optional<AnimationComponent> clip = clipOf(registry, assets, fainted);
    if (clip)
        registry.add<AnimationComponent>(id, *clip);
    registry.add<FaintComponent>(id, FaintComponent{config.faintBlink, footprint});
    registry.add<OneShotComponent>(id);
    registry.add<LifetimeComponent>(id).remainingSeconds = seconds(config);
    return id;
}

bool FaintEffect::isHidden(const Registry &registry, EntityID id)
{
    if (registry.has<DownComponent>(id))
        return true;
    const auto *faint = registry.get<FaintComponent>(id);
    const auto *lifetime = registry.get<LifetimeComponent>(id);
    if (!faint || !lifetime || faint->blink <= 0.f)
        return false;
    // Counted from the end: shown, hidden, shown, ... and before all of them hurt.
    const float part = lifetime->remainingSeconds / faint->blink;
    return part < 2.f * static_cast<float>(kBlinks) && static_cast<int>(part) % 2 == 1;
}

} // namespace pokemon_rpg
