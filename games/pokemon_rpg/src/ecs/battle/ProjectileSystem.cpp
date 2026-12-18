#include "pokemon_rpg/ecs/battle/ProjectileSystem.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/math/AABB.h"
#include "pokemon_rpg/ecs/battle/CastWindup.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/world/INavigationQuery.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;

namespace ProjectileSystem
{
namespace
{
    struct Contact
    {
        EntityID target;
        float t = 0.f; // of the way, 0 to 1
    };

    Vec2f along(Vec2f from, Vec2f delta, float t) { return {from.x + delta.x * t, from.y + delta.y * t}; }

    bool abandoned(const Registry &registry, const ProjectileComponent &projectile)
    {
        return !registry.alive(projectile.attacker) || !registry.has<CombatantComponent>(projectile.attacker);
    }

    // The first opposing combatant its cube touches on the way from `from` by `delta`.
    std::optional<Contact> firstTarget(const Registry &registry, const ProjectileComponent &projectile,
                                       const ZSpan &span, Vec2f from, Vec2f delta)
    {
        const AABB box = footprintOf(from, projectile.shape);
        std::optional<Contact> best;
        registry.each<CombatantComponent, PositionComponent, CollisionComponent>(
            [&](EntityID id, const CombatantComponent &combatant, const PositionComponent &at,
                const CollisionComponent &collision)
        {
            if (combatant.side == projectile.side)
                return;
            const auto *elevation = registry.get<ElevationComponent>(id);
            const Volume target = CollisionQuery::volumeOf(collision, at.x, at.y, elevation ? elevation->z : 0.f);
            if (!target.span.overlaps(span))
                return;
            const float t = MoveMotionSystem::sweepEntry(box, delta, target.footprint);
            if (t >= 0.f && (!best || t < best->t || (t == best->t && id.index < best->target.index)))
                best = Contact{id, t};
        });
        return best;
    }

    // Whether the tile under a point lets it through; not off the map.
    bool isOpen(const INavigationQuery &navigation, Vec2f point)
    {
        // 1 px wide: a box without a width on a tile's edge would lie on no tile.
        return navigation.isPassable(AABB{point.x - 0.5f, point.y - 0.5f, 1.f, 1.f},
                                     Traversal::Walking | Traversal::Surfing | Traversal::Flying);
    }

    // How far its middle comes before a wall or a prop stops it; none if nothing does.
    std::optional<float> firstObstacle(const Registry &registry, const INavigationQuery &navigation,
                                       const SpatialIndex &spatial, const ZSpan &span, Vec2f from, Vec2f delta)
    {
        std::optional<float> best;
        const AABB point{from.x, from.y, 0.f, 0.f};
        const AABB way{std::min(from.x, from.x + delta.x), std::min(from.y, from.y + delta.y), std::abs(delta.x),
                       std::abs(delta.y)};
        spatial.query(way, [&](EntityID id)
        {
            const auto *collision = registry.get<CollisionComponent>(id);
            const auto *pos = registry.get<PositionComponent>(id);
            if (!collision || !pos || !collision->solid || registry.has<ElevationComponent>(id) ||
                registry.has<CombatantComponent>(id))
                return false;
            const Volume prop = CollisionQuery::volumeOf(*collision, pos->x, pos->y);
            if (!prop.span.overlaps(span))
                return false;
            const float t = MoveMotionSystem::sweepEntry(point, delta, prop.footprint);
            if (t >= 0.f && (!best || t < *best))
                best = t;
            return false;
        });

        if (!isOpen(navigation, along(from, delta, 1.f)))
        {
            float open = 0.f;
            float closed = 1.f;
            for (int i = 0; i < 6; ++i) // a 64th of a sub-step: less than a pixel
            {
                const float middle = (open + closed) / 2.f;
                (isOpen(navigation, along(from, delta, middle)) ? open : closed) = middle;
            }
            best = std::min(best.value_or(1.f), open);
        }
        return best;
    }

    // Flies on; false when it is over, with `pos` where that is.
    bool advance(const Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial,
                 const FloatRect &limits, std::vector<MoveHit> &hits, ProjectileComponent &projectile,
                 PositionComponent &pos, float dt)
    {
        if (abandoned(registry, projectile))
            return false;
        const float half = projectile.shape.size / 2.f;
        const ZSpan span{projectile.z - half, projectile.z + half};
        const float step = std::min(projectile.shape.speed * dt, projectile.shape.range - projectile.travelled);
        // Short ones: walls are looked up at the end of each only.
        const float subStep = std::max(1.f, half);
        for (float done = 0.f; done < step;)
        {
            const float d = std::min(subStep, step - done);
            const Vec2f from{pos.x, pos.y};
            const Vec2f delta{projectile.dir.x * d, projectile.dir.y * d};
            const std::optional<Contact> target = firstTarget(registry, projectile, span, from, delta);
            const std::optional<float> obstacle = firstObstacle(registry, navigation, spatial, span, from, delta);
            const bool hit = target && (!obstacle || target->t <= *obstacle);
            const float t = hit ? target->t : obstacle.value_or(1.f);
            const Vec2f to = along(from, delta, t);
            pos = PositionComponent{to.x, to.y};
            if (hit)
                hits.push_back(MoveHit{projectile.attacker, target->target, projectile.move});
            if (hit || obstacle || !limits.contains(to))
                return false;
            done += d;
            projectile.travelled += d;
        }
        return projectile.travelled < projectile.shape.range - 1e-3f;
    }

    // Destroys the projectile and leaves its ProjectileEndComponent where it was.
    void end(Registry &registry, EntityID id)
    {
        const auto &projectile = *registry.get<ProjectileComponent>(id);
        const ProjectileEndComponent end{projectile.move, projectile.dir, projectile.z};
        const PositionComponent at = *registry.get<PositionComponent>(id);
        registry.destroy(id);
        const EntityID mark = registry.create();
        registry.add<PositionComponent>(mark, at);
        registry.add<ProjectileEndComponent>(mark, end);
    }
}

AABB footprintOf(Vec2f centre, const ProjectileShape &shape)
{
    return AABB{centre.x - shape.size / 2.f, centre.y - shape.size / 2.f, shape.size, shape.size};
}

void update(Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial,
            const FloatRect &limits, std::vector<MoveHit> &hits, float dt)
{
    struct Release
    {
        ProjectileComponent projectile;
        Vec2f centre;
    };
    std::vector<Release> released;
    runCastWindups<ProjectileState>(registry, dt, [&released](const CastRelease &cast, const ProjectileState &state)
    {
        ProjectileComponent projectile;
        projectile.attacker = cast.user;
        projectile.side = cast.side;
        projectile.move = cast.move;
        projectile.dir = state.dir;
        projectile.shape = state.shape;
        projectile.z = cast.z + state.shape.height;
        released.push_back({projectile, cast.centre});
    });
    for (const Release &release : released)
    {
        const EntityID id = registry.create();
        registry.add<PositionComponent>(id, release.centre.x, release.centre.y);
        registry.add<ProjectileComponent>(id, release.projectile);
    }

    std::vector<EntityID> over;
    registry.each<ProjectileComponent, PositionComponent>(
        [&](EntityID id, ProjectileComponent &projectile, PositionComponent &pos)
    {
        if (!advance(registry, navigation, spatial, limits, hits, projectile, pos, dt))
            over.push_back(id);
    });
    for (const EntityID id : over)
        end(registry, id);
}

void endAbandoned(Registry &registry)
{
    for (const EntityID id : registry.collect<ProjectileComponent, PositionComponent>())
        if (abandoned(registry, *registry.get<ProjectileComponent>(id)))
            end(registry, id);
}
} // namespace ProjectileSystem

} // namespace pokemon_rpg
