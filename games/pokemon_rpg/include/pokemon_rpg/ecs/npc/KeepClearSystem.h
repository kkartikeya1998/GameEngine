#pragma once

#include "engine/math/Vec2.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// KeepClearSystem: keeps the wanderers out of a battle they aren't in
// (docs/16_battle_state, D181). Runs after CreatureAISystem, whose move intents it
// turns, and before MovementSystem moves by them. The wander AI isn't told: it
// gives up a target it can't reach, as ever. Writes ActorIntentComponent::move only.
// ---------------------------------------------------------------------------
namespace KeepClearSystem
{
    // For every wanderer (WanderAIComponent) that is not in the battle
    // (BattleQuery::inBattle), by its position and the circle around `centre`, in
    // world px, whose edge is inside:
    // - Inside it walks straight out, whatever it was about to do. One that hops or
    //   comes down to land does that first, standing: a hop mustn't carry it over a low top,
    //   nor a landing onto water.
    // - Outside, when this step of `dt` seconds would end inside, the part of its way
    //   that leads in is taken off: it walks along the edge, or stands.
    // MovementSystem may still block one axis of a way along the edge (a prop), and
    // the other then leads in by less than a step: the next step walks it out.
    void update(engine::Registry &registry, engine::Vec2f centre, float radius, float dt);
}

} // namespace pokemon_rpg
