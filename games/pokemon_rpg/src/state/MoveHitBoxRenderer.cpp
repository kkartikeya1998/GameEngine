#include "pokemon_rpg/state/MoveHitBoxRenderer.h"

#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/math/AABB.h"
#include "engine/math/Rect.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/BurstComponent.h"
#include "pokemon_rpg/ecs/battle/BurstSystem.h"
#include "pokemon_rpg/ecs/battle/ConeComponent.h"
#include "pokemon_rpg/ecs/battle/ConeSystem.h"
#include "pokemon_rpg/ecs/battle/DashState.h"
#include "pokemon_rpg/ecs/battle/HitShape.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/battle/ProjectileSystem.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/battle/WaveSystem.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/state/BattleAreaRenderer.h"
#include "pokemon_rpg/world/Volume.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::Vec2f;

namespace
{
    void submitOutline(RenderSystem &renderSystem, const AABB &footprint, float z, float depth)
    {
        constexpr float kLine = MoveHitBoxRenderer::kLine;
        const FloatRect box{{footprint.x, footprint.y - z}, {footprint.width, footprint.height}};
        const FloatRect inside{{box.position.x + kLine, box.position.y + kLine},
                               {box.size.x - 2.f * kLine, box.size.y - 2.f * kLine}};
        for (const FloatRect &side : BattleAreaRenderer::frame(box, inside))
            renderSystem.submitRect(RenderLayer::ForegroundEffects, depth, side.position.x, side.position.y,
                                    side.size.x, side.size.y, MoveHitBoxRenderer::kColor);
    }

    void submitBox(RenderSystem &renderSystem, const AABB &footprint, const ZSpan &span, float depth)
    {
        submitOutline(renderSystem, footprint, span.bottom, depth);
        if (span.top != kUnbounded)
            submitOutline(renderSystem, footprint, span.top, depth);
    }

    // A shape that isn't a box: dots along its edge, at the bottom and, if it has one, at the top.
    void submitEdge(RenderSystem &renderSystem, const std::vector<Vec2f> &edge, const ZSpan &span, float depth)
    {
        constexpr float kLine = MoveHitBoxRenderer::kLine;
        const auto submitAt = [&](float z)
        {
            for (const Vec2f &point : edge)
                renderSystem.submitRect(RenderLayer::ForegroundEffects, depth, point.x - kLine / 2.f,
                                        point.y - z - kLine / 2.f, kLine, kLine, MoveHitBoxRenderer::kColor);
        };
        submitAt(span.bottom);
        if (span.top != kUnbounded)
            submitAt(span.top);
    }
}

void MoveHitBoxRenderer::submit(RenderSystem &renderSystem, const Registry &registry)
{
    registry.each<WaveComponent, PositionComponent>(
        [&](EntityID, const WaveComponent &wave, const PositionComponent &pos)
    {
        submitEdge(renderSystem,
                   HitShape::convexEdge(WaveSystem::footprintOf({pos.x, pos.y}, wave.dir, wave.shape),
                                        MoveHitBoxRenderer::kDots),
                   ZSpan{wave.z, wave.z + wave.shape.height}, pos.y);
    });

    registry.each<ProjectileComponent, PositionComponent>(
        [&](EntityID, const ProjectileComponent &projectile, const PositionComponent &pos)
    {
        const float half = projectile.shape.size / 2.f;
        submitBox(renderSystem, ProjectileSystem::footprintOf({pos.x, pos.y}, projectile.shape),
                  ZSpan{projectile.z - half, projectile.z + half}, pos.y);
    });

    registry.each<BurstComponent, PositionComponent>(
        [&](EntityID, const BurstComponent &burst, const PositionComponent &pos)
    {
        const Vec2f radii = BurstSystem::reachOf(burst);
        if (radii.x > 0.f)
            submitEdge(renderSystem, HitShape::ellipseEdge({pos.x, pos.y}, radii, MoveHitBoxRenderer::kDots),
                       ZSpan{burst.z, burst.shape.groundOnly ? kUnbounded : burst.z + burst.shape.height}, pos.y);
    });

    registry.each<ConeComponent, PositionComponent>(
        [&](EntityID, const ConeComponent &cone, const PositionComponent &pos)
    {
        submitEdge(renderSystem,
                   HitShape::convexEdge(ConeSystem::triangleOf({pos.x, pos.y}, cone), MoveHitBoxRenderer::kDots),
                   ZSpan{cone.z, cone.z + cone.shape.height}, pos.y);
    });

    // A dasher without a collider touches nobody.
    registry.each<ActionComponent, PositionComponent, CollisionComponent>(
        [&](EntityID id, const ActionComponent &action, const PositionComponent &pos,
            const CollisionComponent &collision)
    {
        const auto *dash = ActorAction::motion<DashState>(&action);
        if (!dash || dash->phase != DashPhase::Out)
            return;
        const auto *elevation = registry.get<ElevationComponent>(id);
        const float z = elevation ? elevation->z : 0.f;
        submitBox(renderSystem, collision.resolve(pos.x, pos.y), ZSpan{z, z + dash->reach}, pos.y);
    });
}

} // namespace pokemon_rpg
