#include "pokemon_rpg/ecs/graphics/OneShotEffect.h"

#include <cmath>
#include <numeric>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::AnimationSet;
using engine::AssetDatabase;
using engine::CollisionComponent;
using engine::Direction;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::Vec2f;

EntityID OneShotEffect::spawn(Registry &registry, const AssetDatabase &assets, const Spec &spec)
{
    const AnimationSet *set = assets.find<AnimationSet>(spec.set);
    if (!set)
        return engine::NullEntity;
    const auto found = set->clips.find(spec.clip);
    if (found == set->clips.end())
        return engine::NullEntity;
    const AnimationSet::Clip &clip = found->second;

    const EntityID id = registry.create();
    registry.add<PositionComponent>(id, spec.position.x, spec.position.y);
    SpriteAssetComponent sprite{spec.set, spec.layer, set->scale};
    sprite.sortOffset = spec.sortOffset;
    registry.add<SpriteAssetComponent>(id, sprite);
    SpriteFrameComponent frame{spec.clip, clip.imagePath, clip.frameRect(Direction::DOWN, 0), clip.frameSize.x};
    frame.offset = clip.offsetOf(0);
    registry.add<SpriteFrameComponent>(id, frame);
    registry.add<AnimationComponent>(id, spec.clip);
    if (spec.pose)
        registry.add<EffectPoseComponent>(id, *spec.pose);
    registry.add<OneShotComponent>(id);
    registry.add<LifetimeComponent>(id).remainingSeconds =
        std::accumulate(clip.durations.begin(), clip.durations.end(), 0.f);
    return id;
}

void OneShotEffect::advance(Registry &registry, engine::AnimationSystem &animation, float dt)
{
    for (const EntityID id : registry.collect<OneShotComponent, LifetimeComponent>())
    {
        auto &lifetime = *registry.get<LifetimeComponent>(id);
        lifetime.remainingSeconds -= dt;
        if (lifetime.remainingSeconds <= 0.f)
            registry.destroy(id);
        else
            animation.updateOne(registry, id, dt);
    }
}

std::optional<Vec2f> bodyMiddle(const Registry &registry, EntityID id)
{
    const auto *pos = registry.get<PositionComponent>(id);
    if (!pos)
        return std::nullopt;
    const auto *elevation = registry.get<ElevationComponent>(id);
    const Volume body =
        CollisionQuery::volumeOf(registry.get<CollisionComponent>(id), pos->x, pos->y, elevation ? elevation->z : 0.f);
    const float up = std::isfinite(body.span.top) ? (body.span.bottom + body.span.top) / 2.f : body.span.bottom;
    return Vec2f{body.footprint.x + body.footprint.width / 2.f, body.footprint.y + body.footprint.height / 2.f - up};
}

} // namespace pokemon_rpg
