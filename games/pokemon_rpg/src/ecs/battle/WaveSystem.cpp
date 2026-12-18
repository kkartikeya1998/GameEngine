#include "pokemon_rpg/ecs/battle/WaveSystem.h"

#include <algorithm>
#include <utility>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/battle/WaveComponent.h"
#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;
using engine::VelocityComponent;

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
        registry.each<ActionComponent>([&](EntityID id, ActionComponent &action)
        {
            auto *state = ActorAction::motion<WaveState>(&action);
            if (!state)
                return;
            const auto *pos = registry.get<PositionComponent>(id);
            const auto *combatant = registry.get<CombatantComponent>(id);
            if (!pos || !combatant)
            {
                ActorAction::finish(action); // it left the battle
                return;
            }
            const Vec2f centre = MoveMotionSystem::centreOf(registry.get<CollisionComponent>(id), *pos);
            if (state->aim)
                state->dir = MoveMotionSystem::directionTo(centre, *state->aim, state->dir);
            // Faces the aim, whichever way it walks (DirectionSystem runs after).
            if (auto *velocity = registry.get<VelocityComponent>(id); velocity && registry.has<MovementStateComponent>(id))
                *velocity = VelocityComponent{state->dir.x, state->dir.y};

            state->windup -= dt;
            if (state->windup > 0.f)
                return;
            WaveComponent wave;
            wave.attacker = id;
            wave.side = combatant->side;
            wave.move = ActorAction::usingMove(&action)->move;
            wave.dir = state->dir;
            wave.shape = state->shape;
            wave.z = zOf(registry, id);
            const float ahead = wave.shape.size / 2.f; // so it isn't behind its user
            released.push_back({std::move(wave), {centre.x + state->dir.x * ahead, centre.y + state->dir.y * ahead}});
            ActorAction::finish(action);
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
        const WaveEndComponent end{wave.move, wave.dir, wave.z, wave.shape.size};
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
        const Vec2f delta{wave.dir.x * step, wave.dir.y * step};
        const AABB from = footprintOf({pos.x, pos.y}, wave.shape);
        const ZSpan span{wave.z, wave.z + wave.shape.height};
        registry.each<CombatantComponent, PositionComponent, CollisionComponent>(
            [&](EntityID id, const CombatantComponent &combatant, const PositionComponent &at,
                const CollisionComponent &box)
        {
            if (combatant.side == wave.side || std::ranges::find(wave.hit, id) != wave.hit.end())
                return;
            const Volume target = CollisionQuery::volumeOf(box, at.x, at.y, zOf(registry, id));
            if (!target.span.overlaps(span) || MoveMotionSystem::sweepEntry(from, delta, target.footprint) < 0.f)
                return;
            wave.hit.push_back(id);
            hits.push_back(MoveHit{wave.attacker, id, wave.move});
        });
        pos.x += delta.x;
        pos.y += delta.y;
        wave.travelled += step;
        return wave.travelled < wave.shape.range && limits.contains({pos.x, pos.y});
    }
}

AABB footprintOf(Vec2f centre, const WaveShape &shape)
{
    return AABB{centre.x - shape.size / 2.f, centre.y - shape.size / 2.f, shape.size, shape.size};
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
