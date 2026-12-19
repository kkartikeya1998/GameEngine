#include "pokemon_rpg/ecs/battle/WaveSystem.h"

#include <algorithm>
#include <utility>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/ecs/battle/CastWindup.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;

namespace WaveSystem
{
namespace
{
    struct Release
    {
        WaveComponent wave;
        Vec2f centre;
    };

    float zOf(const Registry &registry, EntityID id)
    {
        const auto *elevation = registry.get<ElevationComponent>(id);
        return elevation ? elevation->z : 0.f;
    }

    // Runs the windups down; the waves that are let go in this step.
    std::vector<Release> cast(Registry &registry, float dt)
    {
        std::vector<Release> released;
        runCastWindups<WaveState>(registry, dt, [&released](const CastRelease &cast, const WaveState &state)
        {
            WaveComponent wave;
            wave.attacker = cast.user;
            wave.side = cast.side;
            wave.move = cast.move;
            wave.dir = state.dir;
            wave.shape = state.shape;
            wave.z = cast.z;
            const Vec2f middle = cast.centre + state.dir * (wave.shape.depth / 2.f); // so it isn't behind its user
            released.push_back({std::move(wave), middle});
        });
        return released;
    }

    bool abandoned(const Registry &registry, const WaveComponent &wave)
    {
        return !registry.alive(wave.attacker) || !registry.has<CombatantComponent>(wave.attacker);
    }

    // Destroys the wave and leaves its WaveEndComponent where it was.
    void end(Registry &registry, EntityID id)
    {
        const auto &wave = *registry.get<WaveComponent>(id);
        const WaveEndComponent end{wave.move, wave.dir, wave.z, wave.shape};
        const PositionComponent at = *registry.get<PositionComponent>(id);
        registry.destroy(id);
        const EntityID mark = registry.create();
        registry.add<PositionComponent>(mark, at);
        registry.add<WaveEndComponent>(mark, end);
    }

    // Moves the wave; false when it is over.
    bool advance(const Registry &registry, const FloatRect &limits, std::vector<MoveHit> &hits, WaveComponent &wave,
                 PositionComponent &pos, float dt)
    {
        if (abandoned(registry, wave))
            return false;
        const float step = std::min(wave.shape.speed * dt, wave.shape.range - wave.travelled);
        const Vec2f middle{pos.x, pos.y};
        // What it passes over in this step: its footprint, longer by the step.
        const HitShape::Quad swept = HitShape::boxTowards(middle - wave.dir * (wave.shape.depth / 2.f), wave.dir,
                                                          wave.shape.depth + step, wave.shape.width);
        const ZSpan span{wave.z, wave.z + wave.shape.height};
        registry.each<CombatantComponent, PositionComponent, CollisionComponent>(
            [&](EntityID id, const CombatantComponent &combatant, const PositionComponent &at,
                const CollisionComponent &box)
        {
            if (combatant.side == wave.side || std::ranges::find(wave.hit, id) != wave.hit.end())
                return;
            const Volume target = CollisionQuery::volumeOf(box, at.x, at.y, zOf(registry, id));
            if (!target.span.overlaps(span) || !HitShape::convexOverlaps(swept, target.footprint))
                return;
            wave.hit.push_back(id);
            hits.push_back(MoveHit{wave.attacker, id, wave.move});
        });
        pos.x += wave.dir.x * step;
        pos.y += wave.dir.y * step;
        wave.travelled += step;
        return wave.travelled < wave.shape.range && limits.contains({pos.x, pos.y});
    }
}

HitShape::Quad footprintOf(Vec2f centre, Vec2f dir, const WaveShape &shape)
{
    return HitShape::boxTowards(centre - dir * (shape.depth / 2.f), dir, shape.depth, shape.width);
}

void update(Registry &registry, const FloatRect &limits, std::vector<MoveHit> &hits, float dt)
{
    // Created after the walk over the actions, which may not add components.
    for (Release &release : cast(registry, dt))
    {
        const EntityID id = registry.create();
        registry.add<PositionComponent>(id, release.centre.x, release.centre.y);
        registry.add<WaveComponent>(id, std::move(release.wave));
    }

    std::vector<EntityID> over;
    registry.each<WaveComponent, PositionComponent>([&](EntityID id, WaveComponent &wave, PositionComponent &pos)
    {
        if (!advance(registry, limits, hits, wave, pos, dt))
            over.push_back(id);
    });
    for (const EntityID id : over)
        end(registry, id);
}

void endAbandoned(Registry &registry)
{
    for (const EntityID id : registry.collect<WaveComponent, PositionComponent>())
        if (abandoned(registry, *registry.get<WaveComponent>(id)))
            end(registry, id);
}
} // namespace WaveSystem

} // namespace pokemon_rpg
