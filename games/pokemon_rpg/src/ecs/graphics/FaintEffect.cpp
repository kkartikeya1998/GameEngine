#include "pokemon_rpg/ecs/graphics/FaintEffect.h"

#include <optional>
#include <string>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/animation/MovementAnimationSystem.h"
#include "pokemon_rpg/ecs/graphics/OneShotEffect.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::AnimationComponent;
using engine::AnimationSet;
using engine::AssetDatabase;
using engine::CollisionComponent;
using engine::DirectionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;

namespace
{
    // `from`'s T for `to`, if it has one. By a copy: the add may move the pool.
    template <typename T>
    void copy(Registry &registry, EntityID from, EntityID to)
    {
        if (const T *component = registry.get<T>(from))
        {
            const T value = *component;
            registry.add<T>(to, value);
        }
    }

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
    const auto *position = registry.get<PositionComponent>(fainted);
    if (!position || !registry.has<SpriteAssetComponent>(fainted) || !registry.has<SpriteFrameComponent>(fainted))
        return engine::NullEntity;
    const auto *collider = registry.get<CollisionComponent>(fainted);
    const AABB footprint =
        collider ? collider->resolve(position->x, position->y) : AABB{position->x, position->y, 0.f, 0.f};
    const std::optional<AnimationComponent> clip = clipOf(registry, assets, fainted);

    const EntityID id = registry.create();
    copy<PositionComponent>(registry, fainted, id);
    copy<DirectionComponent>(registry, fainted, id);
    copy<ElevationComponent>(registry, fainted, id);
    copy<SpriteAssetComponent>(registry, fainted, id);
    copy<SpriteFrameComponent>(registry, fainted, id); // until AnimationSystem runs
    if (clip)
        registry.add<AnimationComponent>(id, *clip);
    registry.add<FaintComponent>(id, FaintComponent{config.faintBlink, footprint});
    registry.add<OneShotComponent>(id);
    registry.add<LifetimeComponent>(id).remainingSeconds = seconds(config);
    return id;
}

bool FaintEffect::isHidden(const Registry &registry, EntityID id)
{
    const auto *faint = registry.get<FaintComponent>(id);
    const auto *lifetime = registry.get<LifetimeComponent>(id);
    if (!faint || !lifetime || faint->blink <= 0.f)
        return false;
    // Counted from the end: shown, hidden, shown, ... and before all of them hurt.
    const float part = lifetime->remainingSeconds / faint->blink;
    return part < 2.f * static_cast<float>(kBlinks) && static_cast<int>(part) % 2 == 1;
}

} // namespace pokemon_rpg
