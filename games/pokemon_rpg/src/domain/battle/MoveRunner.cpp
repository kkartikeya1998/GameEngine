#include "pokemon_rpg/domain/battle/MoveRunner.h"

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/physics/Volume.h"
#include "pokemon_rpg/content/metadata/MoveMotions.h"
#include "pokemon_rpg/ecs/battle/BurstComponent.h"
#include "pokemon_rpg/ecs/battle/ConeComponent.h"
#include "pokemon_rpg/ecs/battle/DashState.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::Direction;
using engine::DirectionComponent;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;
using engine::kUnbounded;

namespace
{
    // A unit vector for a facing; down for none.
    Vec2f unitOf(Direction facing)
    {
        constexpr float d = 0.70710678f;
        switch (facing)
        {
        case Direction::UP: return {0.f, -1.f};
        case Direction::UP_RIGHT: return {d, -d};
        case Direction::RIGHT: return {1.f, 0.f};
        case Direction::DOWN_RIGHT: return {d, d};
        case Direction::DOWN_LEFT: return {-d, d};
        case Direction::LEFT: return {-1.f, 0.f};
        case Direction::UP_LEFT: return {-d, -d};
        case Direction::DOWN:
        case Direction::NONE: break;
        }
        return {0.f, 1.f};
    }

    // From the middle of the user's box to the aim; its facing if they are the same point.
    Vec2f directionOf(const MoveStart &start, const PositionComponent &pos, const Registry &registry)
    {
        const auto *direction = registry.get<DirectionComponent>(start.user);
        return MoveMotionSystem::directionTo(
            MoveMotionSystem::centreOf(registry.get<CollisionComponent>(start.user), pos), start.aim,
            unitOf(direction ? direction->facing : Direction::NONE));
    }

    std::optional<MotionState> beginDash(const DashMotion &motion, const MoveStart &start, const Registry &registry)
    {
        const auto *pos = registry.get<PositionComponent>(start.user);
        if (!pos)
            return std::nullopt;
        DashState dash;
        dash.origin = {pos->x, pos->y};
        dash.dir = directionOf(start, *pos, registry);
        dash.aim = start.aim;
        dash.maxDistance = motion.range * start.tileSize;
        dash.speed = motion.speed * start.tileSize;
        dash.reach = motion.reach ? *motion.reach * start.tileSize : kUnbounded;
        dash.windup = motion.windup;
        dash.phase = motion.windup > 0.f ? DashPhase::Windup : DashPhase::Out;
        return MotionState{dash};
    }

    std::optional<MotionState> beginWave(const WaveMotion &motion, const MoveStart &start, const Registry &registry)
    {
        const auto *pos = registry.get<PositionComponent>(start.user);
        if (!pos)
            return std::nullopt;
        WaveState wave;
        wave.dir = directionOf(start, *pos, registry);
        wave.aim = start.aim;
        wave.windup = motion.windup;
        wave.shape = WaveShape{motion.range * start.tileSize, motion.speed * start.tileSize,
                               motion.width * start.tileSize, motion.depth * start.tileSize,
                               motion.height * start.tileSize};
        return MotionState{wave};
    }

    std::optional<MotionState> beginProjectile(const ProjectileMotion &motion, const MoveStart &start,
                                               const Registry &registry)
    {
        const auto *pos = registry.get<PositionComponent>(start.user);
        if (!pos)
            return std::nullopt;
        ProjectileState projectile;
        projectile.dir = directionOf(start, *pos, registry);
        projectile.aim = start.aim;
        projectile.windup = motion.windup;
        projectile.shape = ProjectileShape{motion.range * start.tileSize, motion.speed * start.tileSize,
                                           motion.size * start.tileSize, motion.height * start.tileSize};
        return MotionState{projectile};
    }

    std::optional<MotionState> beginBurst(const BurstMotion &motion, const MoveStart &start, const Registry &registry)
    {
        const auto *pos = registry.get<PositionComponent>(start.user);
        if (!pos)
            return std::nullopt;
        BurstState burst;
        burst.dir = directionOf(start, *pos, registry);
        burst.aim = start.aim;
        burst.windup = motion.windup;
        burst.range = motion.range.value_or(0.f) * start.tileSize;
        burst.shape = BurstShape{{motion.radius * start.tileSize, motion.radiusY * start.tileSize},
                                 motion.height * start.tileSize, motion.delay, motion.grow, motion.groundOnly};
        return MotionState{burst};
    }

    std::optional<MotionState> beginCone(const ConeMotion &motion, const MoveStart &start, const Registry &registry)
    {
        const auto *pos = registry.get<PositionComponent>(start.user);
        if (!pos)
            return std::nullopt;
        ConeState cone;
        cone.dir = directionOf(start, *pos, registry);
        cone.aim = start.aim;
        cone.windup = motion.windup;
        cone.shape = ConeShape{motion.range * start.tileSize, motion.width * start.tileSize,
                               motion.speed * start.tileSize, motion.duration, motion.height * start.tileSize};
        return MotionState{cone};
    }
}

std::optional<MotionState> MoveRunner::prepare(const MoveMetadata &move, const MoveStart &start,
                                               const Registry &registry) const
{
    if (!move.motion)
        return std::nullopt;
    const AnyHandler *handler = find(*move.motion);
    return handler ? (*handler)(*move.motion, start, registry) : std::nullopt;
}

MoveRunner MoveRunner::withBuiltinMotions()
{
    MoveRunner runner;
    runner.add<DashMotion>(beginDash);
    runner.add<WaveMotion>(beginWave);
    runner.add<ProjectileMotion>(beginProjectile);
    runner.add<BurstMotion>(beginBurst);
    runner.add<ConeMotion>(beginCone);
    return runner;
}

} // namespace pokemon_rpg
