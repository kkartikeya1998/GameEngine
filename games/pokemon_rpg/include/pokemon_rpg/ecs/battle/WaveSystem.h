#pragma once
#include <vector>

#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/ecs/battle/HitShape.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
struct MoveHit;
struct WaveShape;

// ---------------------------------------------------------------------------
// WaveSystem — the moves that hit an area (Surf): runs down the windup of every
// action whose motion is a WaveState, then finishes the action and creates the
// wave, its back at the middle of its user; and moves every WaveComponent.
//
// A wave is a front, a box turned to its way (D194): whoever stands nearer is hit earlier.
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

    // The footprint of a wave whose middle is `centre` and that goes towards `dir`.
    HitShape::Quad footprintOf(engine::Vec2f centre, engine::Vec2f dir, const WaveShape &shape);
}

} // namespace pokemon_rpg
