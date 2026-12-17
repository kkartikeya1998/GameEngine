#include "pokemon_rpg/domain/battle/MoveRunner.h"

#include <cmath>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/content/metadata/MoveMotions.h"
#include "pokemon_rpg/ecs/battle/DashComponent.h"
#include "pokemon_rpg/world/Volume.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::Direction;
using engine::DirectionComponent;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;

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

    bool beginDash(const DashMotion &motion, const MoveStart &start, Registry &registry)
    {
        const auto *pos = registry.get<PositionComponent>(start.user);
        if (!pos)
            return false;
        Vec2f centre{pos->x, pos->y};
        if (const auto *collision = registry.get<CollisionComponent>(start.user))
        {
            const AABB box = collision->resolve(pos->x, pos->y);
            centre = {box.x + box.width / 2.f, box.y + box.height / 2.f};
        }
        const Vec2f toAim{start.aim.x - centre.x, start.aim.y - centre.y};
        const float length = std::sqrt(toAim.x * toAim.x + toAim.y * toAim.y);
        Vec2f dir{0.f, 1.f};
        if (length > 1e-4f)
            dir = {toAim.x / length, toAim.y / length};
        else if (const auto *direction = registry.get<DirectionComponent>(start.user))
            dir = unitOf(direction->facing);

        DashComponent dash;
        dash.origin = {pos->x, pos->y};
        dash.dir = dir;
        dash.maxDistance = motion.range * start.tileSize;
        dash.speed = motion.speed * start.tileSize;
        dash.reach = motion.reach ? *motion.reach * start.tileSize : kUnbounded;
        dash.windup = motion.windup;
        dash.phase = motion.windup > 0.f ? DashPhase::Windup : DashPhase::Out;
        dash.move = start.move;
        dash.clip = start.clip;
        registry.add<DashComponent>(start.user, dash); // pos isn't used after: another pool anyway
        return true;
    }
}

bool MoveRunner::begin(const MoveMetadata &move, const MoveStart &start, Registry &registry) const
{
    if (!move.motion)
        return false;
    const AnyHandler *handler = find(*move.motion);
    return handler && (*handler)(*move.motion, start, registry);
}

MoveRunner MoveRunner::withBuiltinMotions()
{
    MoveRunner runner;
    runner.add<DashMotion>(beginDash);
    return runner;
}

} // namespace pokemon_rpg
