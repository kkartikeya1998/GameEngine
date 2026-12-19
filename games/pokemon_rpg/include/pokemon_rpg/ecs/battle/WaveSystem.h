#pragma once
#include <vector>

#include "engine/math/AABB.h"
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
struct MoveHit;
struct WaveShape;

// ---------------------------------------------------------------------------
// WaveSystem — the moves that hit an area (Surf): runs down the windup of every
// action whose motion is a WaveState, then finishes the action and creates the
// wave, just ahead of its user; and moves every WaveComponent.
//
// A wave goes through everything: bodies, walls and water. It appends one
// MoveHit for each opposing combatant its footprint passes over, at the first
// touch, whose span overlaps [z, z + height]: one that has jumped higher at
// that moment is hit later if it comes down inside. A reserve is no combatant.
// It is gone after its range, when its middle leaves `limits` (the map, or a
// battle's field), or when its attacker no longer fights. Whichever it was, it
// leaves a WaveEndComponent entity where it was.
// ---------------------------------------------------------------------------
namespace WaveSystem
{
    void update(engine::Registry &registry, const engine::FloatRect &limits, std::vector<MoveHit> &hits, float dt);

    // Ends every wave whose attacker no longer fights, as update would, and moves
    // none: for after a battle, when update doesn't run.
    void endAbandoned(engine::Registry &registry);

    // The footprint of a wave whose middle is `centre`.
    engine::AABB footprintOf(engine::Vec2f centre, const WaveShape &shape);
}

} // namespace pokemon_rpg
