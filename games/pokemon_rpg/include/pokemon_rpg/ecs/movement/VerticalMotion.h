#pragma once

#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/world/Floor.h"

namespace pokemon_rpg
{
struct FlightConfig;
struct JumpConfig;

// ---------------------------------------------------------------------------
// VerticalMotion — the third axis of a move (docs/10_height, *The model* 3–5):
// take-off, the arc, falls and landings, and a flyer's hover. Pure functions of an
// ElevationComponent; MovementSystem calls takeOff before the move along the
// ground and step after it, with the floor under where it ended up.
// ---------------------------------------------------------------------------
namespace VerticalMotion
{
    // A jump's launch speed (world px/s, up) and gravity (world px/s², down).
    struct Arc
    {
        float v0 = 0.f;
        float gravity = 0.f;
    };

    // The arc that rises `height` (world px) and comes back down after
    // `airTime` s: v0 = 4h/T, g = 8h/T². Both must be > 0.
    Arc arcOf(float height, float airTime);

    // The jump in world units: game.json's "jump" (tiles and seconds) at
    // `tileSize` world px per tile.
    struct Jump
    {
        Arc arc;
        float buffer = 0.f;   // s a press in the air is kept
        float recovery = 0.f; // s after a landing before the next take-off
    };

    Jump jumpOf(const JumpConfig &config, float tileSize);

    // Upward speed of an arc at its time t (world px/s; negative coming down).
    float verticalSpeed(const Airborne &airborne, const Arc &arc);

    // How far through a jump of `arc` the arc is, from its vertical speed:
    // (arc.v0 − vz) / (2·arc.v0). 0 at the take-off, 0.5 at the apex, 1 back
    // at the take-off's height and more after it (a longer fall); a fall
    // (v0 = 0) starts at 0.5. Not clamped. 0.5 for an arc without v0. The
    // jump clip's progress (MovementAnimationSystem).
    float progress(const Airborne &airborne, const Arc &arc);

    // The take-off of a step. A press (`pressed`) is kept (jumpBuffer =
    // jump.buffer); a kept press takes off when the entity is grounded and out
    // of recovery: Airborne from its z at jump.arc.v0, and the press is used up.
    // True if it took off.
    bool takeOff(ElevationComponent &elevation, const Jump &jump, bool pressed);

    // One step of `dt` s over `floor` (stored in elevation.floor). Grounded:
    // the recovery runs down; if the floor dropped away (z above it) a fall
    // starts (Airborne, v0 = 0) and is integrated in this step, else z is the
    // floor's. Airborne: t advances, the kept press runs down, and z follows
    // the arc; when it reaches the floor it lands there (Grounded, recovery =
    // jump.recovery). z never ends below the floor. Hovering (a flyer whose
    // model is ballistic again): a fall starts from its z.
    void step(ElevationComponent &elevation, const Jump &jump, const Floor &floor, float dt);

    // The hover in world units: game.json's "flight" (tiles, 1/s and seconds)
    // at `tileSize` world px per tile (D111).
    struct Hover
    {
        float height = 0.f;       // world px above the floor, out of a battle
        float battleHeight = 0.f; // world px above the floor, in one
        float ease = 0.f;         // 1/s
        float bob = 0.f;          // world px, up and down
        float bobPeriod = 1.f;    // s
    };

    Hover hoverOf(const FlightConfig &config, float tileSize);

    // One step of `dt` s of a hover `aboveFloor` world px over `floor`
    // (stored in elevation.floor). From Grounded or Airborne it becomes
    // Hovering from its z (the jump buffer and recovery cleared). The base
    // eases to floor.z + aboveFloor, 1 − e^(−hover.ease·dt) of the way, never
    // below the floor; z is the base plus hover.bob·sin(2π t / bobPeriod),
    // never below the floor. A landing (aboveFloor 0) doesn't bob, and
    // touches down within kTouchDown of the floor: Grounded at the floor's z
    // (no recovery). True if it touched down.
    bool hover(ElevationComponent &elevation, const Hover &hover, float aboveFloor, const Floor &floor, float dt);

    // How close to its floor a landing hover touches down (world px).
    inline constexpr float kTouchDown = 1.f;
}

} // namespace pokemon_rpg
