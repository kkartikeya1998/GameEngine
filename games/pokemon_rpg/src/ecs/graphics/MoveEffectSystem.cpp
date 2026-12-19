#include "pokemon_rpg/ecs/graphics/MoveEffectSystem.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/render/RenderLayer.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/BurstComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ConeComponent.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/graphics/CastEffectComponent.h"
#include "pokemon_rpg/ecs/graphics/EffectPoseComponent.h"
#include "pokemon_rpg/ecs/graphics/OneShotEffect.h"
#include "pokemon_rpg/ecs/graphics/SpriteDepth.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::AnimationComponent;
using engine::AnimationSet;
using engine::AssetDatabase;
using engine::AssetHandle;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderLayer;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::Vec2f;

namespace
{
    // Half way from the middle of a wave's footprint to its lowest point on the screen: it covers
    // whoever stands level with it, and one who stands clearly in front covers it.
    float waveSortOffset(const WaveShape &shape, Vec2f dir)
    {
        return (std::abs(dir.x) * shape.width + std::abs(dir.y) * shape.depth) / 4.f;
    }

    // Gives `id`, on its way in direction `dir` at height z, the art of `move`, once.
    void showTravel(Registry &registry, const AssetDatabase &assets, EntityID id, AssetHandle<MoveMetadata> move,
                    Vec2f dir, float z, float sortOffset)
    {
        if (registry.has<SpriteAssetComponent>(id) || !move)
            return;
        const std::string &effect = assets.get<MoveMetadata>(move).effects.travel;
        const AnimationSet *set = effect.empty() ? nullptr : assets.find<AnimationSet>(effect);
        if (!set)
            return;
        SpriteAssetComponent sprite{effect, RenderLayer::Characters, set->scale};
        sprite.sortOffset = sortOffset;
        registry.add<SpriteAssetComponent>(id, sprite);
        registry.add<SpriteFrameComponent>(id); // AnimationSystem fills it in
        registry.add<AnimationComponent>(id, MoveEffects::kTravelClip);
        registry.add<EffectPoseComponent>(id, poseTowards(dir, z));
    }

    // Destroys a mark; where it was.
    std::optional<Vec2f> take(Registry &registry, EntityID id)
    {
        const auto *pos = registry.get<PositionComponent>(id);
        const std::optional<Vec2f> at = pos ? std::optional<Vec2f>{{pos->x, pos->y}} : std::nullopt;
        registry.destroy(id);
        return at;
    }

    // The art of an impact is a hit from the left, seen from the side, and it can't be
    // turned (D164). So the steeper the shot, the thinner it is on the side the shot
    // came from, and the more of its mirror image is on the other; both have this
    // width for one straight up or down (D165).
    constexpr float kSteepImpactWidth = 0.6f;
    // How steep (|dir.y|) a shot has to be for the second half: a sliver looks broken.
    constexpr float kMirroredImpactFrom = 0.35f;

    void showImpact(Registry &registry, const AssetDatabase &assets, EntityID id)
    {
        const ProjectileEndComponent end = *registry.get<ProjectileEndComponent>(id);
        const std::optional<Vec2f> at = take(registry, id);
        if (!at || !end.move)
            return;
        const auto show = [&](bool mirrored, float width)
        {
            OneShotEffect::spawn(registry, assets,
                                 {.set = assets.get<MoveMetadata>(end.move).effects.impact,
                                  .clip = MoveEffects::kImpactClip,
                                  .position = *at,
                                  .pose = EffectPoseComponent{.z = end.z, .mirrored = mirrored, .stretchX = width}});
        };
        const bool fromRight = end.dir.x < 0.f;
        const float steepness = std::min(1.f, std::abs(end.dir.y));
        show(fromRight, 1.f - (1.f - kSteepImpactWidth) * steepness);
        if (steepness >= kMirroredImpactFrom)
            show(!fromRight, kSteepImpactWidth * steepness);
    }

    void showWaveEnd(Registry &registry, const AssetDatabase &assets, EntityID id)
    {
        const WaveEndComponent end = *registry.get<WaveEndComponent>(id);
        const std::optional<Vec2f> at = take(registry, id);
        if (!at || !end.move)
            return;
        OneShotEffect::spawn(registry, assets,
                             {.set = assets.get<MoveMetadata>(end.move).effects.travel,
                              .clip = MoveEffects::kEndClip,
                              .position = *at,
                              .layer = RenderLayer::Characters,
                              .sortOffset = waveSortOffset(end.shape, end.dir),
                              .pose = poseTowards(end.dir, end.z)});
    }

    // A jet's tip is at y. One that goes up is just behind its user, which covers where
    // it starts; any other is in front of it, and of whoever it goes over.
    float coneSortOffset(const Registry &registry, EntityID user, float y, Vec2f dir, const ConeShape &shape)
    {
        float depth = y;
        if (registry.alive(user))
        {
            const auto *pos = registry.get<PositionComponent>(user);
            const auto *sprite = registry.get<SpriteAssetComponent>(user);
            const auto *elevation = registry.get<ElevationComponent>(user);
            if (pos && sprite)
                depth = elevation ? spriteDepth(*sprite, *pos, elevation->floor) : spriteDepth(*sprite, *pos);
        }
        depth += dir.y < 0.f ? -1.f : 1.f + dir.y * shape.range + shape.width / 4.f;
        return depth - y;
    }

    // How high a jet is drawn: in the middle of what it hits.
    float coneZ(float z, const ConeShape &shape) { return z + shape.height / 2.f; }

    // The jet turns and goes with its user, so it is posed anew each time.
    void showCone(Registry &registry, const AssetDatabase &assets, EntityID id)
    {
        const ConeComponent cone = *registry.get<ConeComponent>(id);
        const auto *pos = registry.get<PositionComponent>(id);
        if (!pos)
            return;
        const float sortOffset = coneSortOffset(registry, cone.attacker, pos->y, cone.dir, cone.shape);
        const float z = coneZ(cone.z, cone.shape);
        showTravel(registry, assets, id, cone.move, cone.dir, z, sortOffset);
        if (auto *sprite = registry.get<SpriteAssetComponent>(id))
            sprite->sortOffset = sortOffset;
        if (auto *pose = registry.get<EffectPoseComponent>(id))
            *pose = poseTowards(cone.dir, z);
    }

    void showConeEnd(Registry &registry, const AssetDatabase &assets, EntityID id)
    {
        const ConeEndComponent end = *registry.get<ConeEndComponent>(id);
        const std::optional<Vec2f> at = take(registry, id);
        if (!at || !end.move)
            return;
        OneShotEffect::spawn(registry, assets,
                             {.set = assets.get<MoveMetadata>(end.move).effects.travel,
                              .clip = MoveEffects::kEndClip,
                              .position = *at,
                              .layer = RenderLayer::Characters,
                              .sortOffset = coneSortOffset(registry, end.user, at->y, end.dir, end.shape),
                              .pose = poseTowards(end.dir, coneZ(end.z, end.shape))});
    }

    // The art is a ring on the ground: its back is behind whoever stands in it, its front
    // before them. The flames of the front stand up over the middle, so the line between
    // the two is half way to the back.
    void showBurst(Registry &registry, const AssetDatabase &assets, EntityID id)
    {
        const BurstStartComponent start = *registry.get<BurstStartComponent>(id);
        const std::optional<Vec2f> at = take(registry, id);
        if (!at || !start.move)
            return;
        for (const EffectPart part : {EffectPart::Above, EffectPart::Below})
            OneShotEffect::spawn(
                registry, assets,
                {.set = assets.get<MoveMetadata>(start.move).effects.burst,
                 .clip = MoveEffects::kBurstClip,
                 .position = *at,
                 .layer = RenderLayer::Characters,
                 .sortOffset = part == EffectPart::Above ? -start.radii.y : start.radii.y,
                 .pose = EffectPoseComponent{.z = start.z, .part = part, .cut = start.radii.y / 2.f}});
    }
}

void MoveEffectSystem::updateCasts(Registry &registry, const AssetDatabase &assets, bool decided)
{
    std::vector<EntityID> shown; // who has the effect of the windup it is in
    for (const EntityID id : registry.collect<CastEffectComponent>())
    {
        auto &cast = *registry.get<CastEffectComponent>(id);
        if (cast.released)
            continue;
        const auto *action = registry.alive(cast.user) ? registry.get<ActionComponent>(cast.user) : nullptr;
        if (!action || !registry.has<CombatantComponent>(cast.user) || ActorAction::isHurt(action) ||
            (decided && !ActorAction::isWindingUp(action)))
        {
            registry.destroy(id);
            continue;
        }
        if (!ActorAction::isWindingUp(action))
        {
            cast.released = true;
            continue;
        }
        shown.push_back(cast.user);
        if (const std::optional<Vec2f> at = bodyMiddle(registry, cast.user))
            *registry.get<PositionComponent>(id) = PositionComponent{at->x, at->y};
    }

    for (const EntityID user : registry.collect<ActionComponent>())
    {
        const auto *action = registry.get<ActionComponent>(user);
        if (!ActorAction::isWindingUp(action) || !registry.has<CombatantComponent>(user) ||
            std::ranges::find(shown, user) != shown.end())
            continue;
        const AssetHandle<MoveMetadata> move = ActorAction::usingMove(action)->move;
        const std::optional<Vec2f> at = bodyMiddle(registry, user);
        if (!move || !at)
            continue;
        const EntityID effect = OneShotEffect::spawn(
            registry, assets,
            {.set = assets.get<MoveMetadata>(move).effects.cast, .clip = MoveEffects::kCastClip, .position = *at});
        if (effect != engine::NullEntity)
            registry.add<CastEffectComponent>(effect, CastEffectComponent{user});
    }
}

void MoveEffectSystem::update(Registry &registry, const AssetDatabase &assets)
{
    for (const EntityID id : registry.collect<WaveComponent>())
    {
        const WaveComponent wave = *registry.get<WaveComponent>(id);
        showTravel(registry, assets, id, wave.move, wave.dir, wave.z, waveSortOffset(wave.shape, wave.dir));
    }
    for (const EntityID id : registry.collect<ProjectileComponent>())
    {
        const ProjectileComponent projectile = *registry.get<ProjectileComponent>(id);
        showTravel(registry, assets, id, projectile.move, projectile.dir, projectile.z, 0.f);
    }
    for (const EntityID id : registry.collect<ConeComponent>())
        showCone(registry, assets, id);
    for (const EntityID id : registry.collect<ConeEndComponent>())
        showConeEnd(registry, assets, id);
    for (const EntityID id : registry.collect<BurstStartComponent>())
        showBurst(registry, assets, id);
    for (const EntityID id : registry.collect<WaveEndComponent>())
        showWaveEnd(registry, assets, id);
    for (const EntityID id : registry.collect<ProjectileEndComponent>())
        showImpact(registry, assets, id);
}

void MoveEffectSystem::hit(Registry &registry, const AssetDatabase &assets, AssetHandle<MoveMetadata> move, Vec2f at)
{
    if (move)
        OneShotEffect::spawn(
            registry, assets,
            {.set = assets.get<MoveMetadata>(move).effects.hit, .clip = MoveEffects::kHitClip, .position = at});
}

} // namespace pokemon_rpg
