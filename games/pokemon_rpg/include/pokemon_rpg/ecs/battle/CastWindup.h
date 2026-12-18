#pragma once
#include "engine/ecs/EntityID.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"

namespace pokemon_rpg
{
// What a move that sends something off on its own (a wave, a projectile) knows of
// its user when the windup is over.
struct CastRelease
{
    engine::EntityID user;
    BattleSide side = BattleSide::Player;
    engine::AssetHandle<MoveMetadata> move;
    engine::Vec2f centre; // of its footprint
    float z = 0.f;        // its feet
};

// Runs the windup of every action whose motion is a TState (with `dir`, `aim` and
// `windup`) down: meanwhile its user faces the aim, whichever way it walks. Where it
// is over the action is finished, after release(const CastRelease &, const TState &),
// which must not change the registry (this walks it). An action whose user left the
// battle is finished without one.
template <typename TState, typename Release>
void runCastWindups(engine::Registry &registry, float dt, Release release)
{
    registry.each<ActionComponent>([&](engine::EntityID id, ActionComponent &action)
    {
        auto *state = ActorAction::motion<TState>(&action);
        if (!state)
            return;
        const auto *pos = registry.get<engine::PositionComponent>(id);
        const auto *combatant = registry.get<CombatantComponent>(id);
        if (!pos || !combatant)
        {
            ActorAction::finish(action);
            return;
        }
        const engine::Vec2f centre = MoveMotionSystem::centreOf(registry.get<engine::CollisionComponent>(id), *pos);
        if (state->aim)
            state->dir = MoveMotionSystem::directionTo(centre, *state->aim, state->dir);
        // DirectionSystem runs after.
        if (auto *velocity = registry.get<engine::VelocityComponent>(id);
            velocity && registry.has<MovementStateComponent>(id))
            *velocity = engine::VelocityComponent{state->dir.x, state->dir.y};

        state->windup -= dt;
        if (state->windup > 0.f)
            return;
        const auto *elevation = registry.get<ElevationComponent>(id);
        release(CastRelease{id, combatant->side, ActorAction::usingMove(&action)->move, centre,
                            elevation ? elevation->z : 0.f},
                *state);
        ActorAction::finish(action);
    });
}

} // namespace pokemon_rpg
