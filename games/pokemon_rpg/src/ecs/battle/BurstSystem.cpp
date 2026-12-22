#include "pokemon_rpg/ecs/battle/BurstSystem.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/physics/Shapes.h"
#include "engine/physics/Volume.h"
#include "pokemon_rpg/ecs/battle/AreaHits.h"
#include "pokemon_rpg/ecs/battle/BurstComponent.h"
#include "pokemon_rpg/ecs/battle/CastWindup.h"
#include "pokemon_rpg/ecs/battle/MovePath.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::SpatialIndex;
using engine::Vec2f;
using engine::Volume;
namespace Shapes = engine::Shapes;

namespace BurstSystem
{
namespace
{
    struct Release
    {
        BurstComponent burst;
        Vec2f centre;
    };

    bool abandoned(const Registry &registry, const BurstComponent &burst)
    {
        return !registry.alive(burst.attacker) || !registry.has<CombatantComponent>(burst.attacker);
    }

    // Where it goes off. The way there is at its user's height, also for a groundOnly one:
    // the rock its user stands on is under it.
    Vec2f placeOf(const Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial,
                  const FloatRect &limits, const CastRelease &cast, const BurstState &state)
    {
        if (state.range <= 0.f)
            return cast.centre;
        float distance = state.range;
        if (state.aim)
            distance = std::min(distance, std::hypot(state.aim->x - cast.centre.x, state.aim->y - cast.centre.y));
        const Vec2f wanted{
            std::clamp(cast.centre.x + state.dir.x * distance, limits.position.x, limits.position.x + limits.size.x),
            std::clamp(cast.centre.y + state.dir.y * distance, limits.position.y, limits.position.y + limits.size.y)};
        return MovePath::reach(registry, navigation, spatial, AreaHits::topOf(cast.z, state.shape.height), cast.centre,
                               wanted);
    }

    // Ages the burst and hits; false when it is over.
    bool advance(const Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial,
                 std::vector<MoveHit> &hits, BurstComponent &burst, Vec2f centre, float dt)
    {
        if (abandoned(registry, burst))
            return false;
        burst.age += dt;
        const Vec2f radii = reachOf(burst);
        if (radii.x > 0.f)
        {
            const bool groundOnly = burst.shape.groundOnly;
            const auto flies = [&registry](EntityID id)
            { return LocomotionRules::isFlying(registry.get<LocomotionComponent>(id)); };
            AreaHits::collect(
                registry, navigation, spatial, burst, burst.shape.height, centre, hits,
                [&](EntityID id, const Volume &target)
                {
                    return (!groundOnly || target.span.bottom <= kGroundTolerance || flies(id)) &&
                           Shapes::ellipseOverlaps(centre, radii, target.footprint);
                },
                [&](EntityID id)
                { return groundOnly && flies(id) ? std::optional(NoEffectReason::Flying) : std::nullopt; });
        }
        return burst.age < burst.shape.delay + burst.shape.grow;
    }
}

Vec2f reachOf(const BurstComponent &burst)
{
    const float grown = burst.age - burst.shape.delay;
    if (grown < 0.f)
        return {0.f, 0.f};
    const float part = burst.shape.grow > 0.f ? std::min(1.f, grown / burst.shape.grow) : 1.f;
    return {burst.shape.radii.x * part, burst.shape.radii.y * part};
}

void update(Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial,
            const FloatRect &limits, std::vector<MoveHit> &hits, float dt)
{
    // Created after the walk over the actions, which may not add components.
    std::vector<Release> released;
    runCastWindups<BurstState>(registry, dt, [&](const CastRelease &cast, const BurstState &state)
    {
        BurstComponent burst;
        burst.attacker = cast.user;
        burst.side = cast.side;
        burst.move = cast.move;
        burst.shape = state.shape;
        burst.z = state.shape.groundOnly ? 0.f : cast.z;
        released.push_back({std::move(burst), placeOf(registry, navigation, spatial, limits, cast, state)});
    });
    for (Release &release : released)
    {
        const EntityID art = registry.create();
        registry.add<PositionComponent>(art, release.centre.x, release.centre.y);
        registry.add<BurstStartComponent>(
            art, BurstStartComponent{release.burst.move, release.burst.shape.radii, release.burst.z});
        const EntityID id = registry.create();
        registry.add<PositionComponent>(id, release.centre.x, release.centre.y);
        registry.add<BurstComponent>(id, std::move(release.burst));
    }

    std::vector<EntityID> over;
    registry.each<BurstComponent, PositionComponent>([&](EntityID id, BurstComponent &burst, PositionComponent &pos)
    {
        if (!advance(registry, navigation, spatial, hits, burst, {pos.x, pos.y}, dt))
            over.push_back(id);
    });
    for (const EntityID id : over)
        registry.destroy(id);
}

void endAbandoned(Registry &registry)
{
    for (const EntityID id : registry.collect<BurstComponent>())
        if (abandoned(registry, *registry.get<BurstComponent>(id)))
            registry.destroy(id);
}
} // namespace BurstSystem

} // namespace pokemon_rpg
