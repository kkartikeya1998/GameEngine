#pragma once

#include <optional>

#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// SwarmSystem — decides where each swarm gathers (docs/12_swarm, D119): the
// focus of its SwarmComponent. How a creature goes there is CreatureAISystem's,
// which runs next and reads it. Writes SwarmComponent only. Pure.
// ---------------------------------------------------------------------------
namespace SwarmSystem
{
    // For every swarm: drops the creatures that are gone, passes the lead of a
    // dead leader to the next living member (D121), then sets the focus to the
    // leader's place, kept inside the territory (D120). While the leader fights
    // (CombatantComponent) the focus stays where it was. A leaderless swarm
    // keeps its focus.
    void update(engine::Registry &registry);

    // Where a wanderer is or will be: its target while it walks, else its
    // position. A combatant's is its position, as its wander state is on hold.
    // None without a position.
    std::optional<engine::Vec2f> placeOf(const engine::Registry &registry, engine::EntityID id);

    // The point of the territory of the swarm on entity `swarm` nearest to
    // `point`: `point` itself when it is inside, or when there is no such swarm.
    engine::Vec2f clampToTerritory(const engine::Registry &registry, engine::EntityID swarm, engine::Vec2f point);
}

} // namespace pokemon_rpg
