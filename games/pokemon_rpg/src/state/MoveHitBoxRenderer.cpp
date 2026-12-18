#include "pokemon_rpg/state/MoveHitBoxRenderer.h"

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/math/AABB.h"
#include "engine/math/Rect.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/DashState.h"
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
}

void MoveHitBoxRenderer::submit(RenderSystem &renderSystem, const Registry &registry)
{
    registry.each<WaveComponent, PositionComponent>(
        [&](EntityID, const WaveComponent &wave, const PositionComponent &pos)
    {
        submitBox(renderSystem, WaveSystem::footprintOf({pos.x, pos.y}, wave.shape),
                  ZSpan{wave.z, wave.z + wave.shape.height}, pos.y);
    });

    registry.each<ProjectileComponent, PositionComponent>(
        [&](EntityID, const ProjectileComponent &projectile, const PositionComponent &pos)
    {
        const float half = projectile.shape.size / 2.f;
        submitBox(renderSystem, ProjectileSystem::footprintOf({pos.x, pos.y}, projectile.shape),
                  ZSpan{projectile.z - half, projectile.z + half}, pos.y);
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
