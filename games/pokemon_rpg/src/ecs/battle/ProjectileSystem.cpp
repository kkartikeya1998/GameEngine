#include "pokemon_rpg/ecs/battle/ProjectileSystem.h"

#include <algorithm>
#include <optional>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/math/AABB.h"
#include "engine/physics/Boxes.h"
#include "engine/physics/Sweep.h"
#include "engine/physics/Volume.h"
#include "pokemon_rpg/ecs/battle/CastWindup.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/MovePath.h"
#include "pokemon_rpg/ecs/battle/ProjectileComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationQuery.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::SpatialIndex;
using engine::Vec2f;
using engine::Volume;
using engine::ZSpan;
namespace Boxes = engine::Boxes;
namespace Sweep = engine::Sweep;

namespace ProjectileSystem
{
namespace
{
    struct Contact
    {
        EntityID target;
        Volume body;   // the target's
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
            const Volume target = Boxes::volumeOf(collision, at.x, at.y, ElevationQuery::zOf(registry, id));
            if (!target.span.overlaps(span))
                return;
            const std::optional<float> t = Sweep::entry(box, delta, target.footprint);
            if (t && (!best || *t < best->t || (*t == best->t && id.index < best->target.index)))
                best = Contact{id, target, *t};
        });
        return best;
    }

    // On the middle of `body`, at its own height kept within it (D189). Taken from the
    // hit itself: a beaten target may be gone before the impact is made.
    void endOn(const Volume &body, ProjectileComponent &projectile, PositionComponent &pos)
    {
        const AABB &box = body.footprint;
        pos = PositionComponent{box.x + box.width / 2.f, box.y + box.height / 2.f};
        projectile.z = std::clamp(projectile.z, body.span.bottom, body.span.top);
    }

    // Flies on; false when it is over, with `pos` (and after a hit its z) where its
    // impact goes.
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
            const std::optional<float> obstacle =
                MovePath::firstObstacle(registry, navigation, spatial, span, from, delta);
            const bool hit = target && (!obstacle || target->t <= *obstacle);
            const float t = hit ? target->t : obstacle.value_or(1.f);
            const Vec2f to = along(from, delta, t);
            pos = PositionComponent{to.x, to.y};
            if (hit)
            {
                hits.push_back(MoveHit{projectile.attacker, target->target, projectile.move});
                endOn(target->body, projectile, pos);
                return false;
            }
            if (obstacle || !limits.contains(to))
                return false;
            done += d;
            projectile.travelled += d;
        }
        return projectile.travelled < projectile.shape.range - 1e-3f;
    }

    // Destroys the projectile and leaves its ProjectileEndComponent at its position.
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
