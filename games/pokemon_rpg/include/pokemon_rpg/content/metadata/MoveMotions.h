#pragma once

#include <optional>
#include <string>

#include "pokemon_rpg/content/metadata/TypeRegistry.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// Move motions — how a move moves its user or what it throws, as parsed data
// (a move's "motion"). Plain, immutable after load. MotionRegistry (content)
// creates them from JSON, keyed by the "type" string; the domain runs them,
// keyed by the C++ type (D52). A new motion is a struct derived from
// MoveMotion and a parser (and validator) added to a MotionRegistry.
// ---------------------------------------------------------------------------
struct MoveMotion
{
    virtual ~MoveMotion() = default;
    std::string type; // the "type" string it was parsed from (set by the registry)
};

// "dash": the user winds up for `windup` s (the tell; it may walk), then rushes up to
// `range` tiles towards the aim at `speed` tiles/s and comes back (Tackle).
// It hits with its footprint up to `reach` tiles above its feet, so a target
// whose feet are higher is missed (the dodge, D85); without a reach it hits at
// any height. range, speed and a given reach > 0; a given windup >= 0.
struct DashMotion : MoveMotion
{
    float range = 0.f;          // tiles
    float speed = 0.f;          // tiles/s
    std::optional<float> reach; // tiles; absent: unbounded
    float windup = 0.f;         // s
};

// "wave": the user winds up for `windup` s (it may walk), then a wave goes off
// towards the aim on its own, `range` tiles at `speed` tiles/s: a front `width` tiles
// across its way and `depth` along it, turned with the aim (D194), that hits every
// opponent it passes over, once each, up to `height` tiles above its user's feet (Surf). Nothing stops it. A given
// windup >= 0, the rest > 0.
struct WaveMotion : MoveMotion
{
    float range = 0.f;  // tiles
    float speed = 0.f;  // tiles/s
    float width = 0.f;  // tiles
    float depth = 0.f;  // tiles
    float height = 0.f; // tiles
    float windup = 0.f; // s
};

// "projectile": the user winds up for `windup` s (it may walk), then a projectile
// flies straight towards the aim on its own, up to `range` tiles at `speed` tiles/s,
// and hits the first opponent it touches (Ember). It hits with a cube of `size`
// tiles whose middle is `height` tiles above its user's feet. Walls and props stop
// it. A given windup >= 0, the rest > 0.
struct ProjectileMotion : MoveMotion
{
    float range = 0.f;  // tiles
    float speed = 0.f;  // tiles/s
    float size = 0.f;   // tiles
    float height = 0.f; // tiles
    float windup = 0.f; // s
};

// "burst": the user winds up for `windup` s (it may walk), then a burst goes off on
// its own: around the user (Lava Plume), or with a `range` at the aim, at most that
// many tiles away (Whirlpool). After `delay` s its reach grows for `grow` s (0: at
// once) to an ellipse on the ground, `radius` tiles to the sides and `radiusY` up and
// down, as the art is drawn; every opponent it reaches is hit once, up to `height`
// tiles above the user's feet. With `groundOnly` it lies on the map's ground, whatever
// its user stands on, and hits only who stands there too (D178); `height` then says only
// which walls and props are in its way. Walls and props protect whoever is behind them.
// A given range > 0, delay, grow and windup >= 0, the rest > 0.
struct BurstMotion : MoveMotion
{
    float radius = 0.f;         // tiles
    float radiusY = 0.f;        // tiles
    float height = 0.f;         // tiles
    std::optional<float> range; // tiles; absent: around the user
    bool groundOnly = false;
    float delay = 0.f;          // s
    float grow = 0.f;           // s
    float windup = 0.f;         // s
};

// "cone": the user winds up for `windup` s, then a jet comes out of it for `duration`
// s (Flamethrower). It may walk all the while; the jet goes with it and turns to the
// aim. Its front goes `range` tiles far at `speed` tiles/s and is `width` tiles wide
// there. Every opponent in it is hit once, up to `height` tiles above its user's feet.
// Walls and props protect whoever is behind them; a hit on the user ends it. A given
// windup >= 0, the rest > 0.
struct ConeMotion : MoveMotion
{
    float range = 0.f;    // tiles
    float width = 0.f;    // tiles
    float speed = 0.f;    // tiles/s
    float duration = 0.f; // s
    float height = 0.f;   // tiles
    float windup = 0.f;   // s
};

// A motion validator's TypeCheck: "motion.<field>: <message>".
using MotionCheck = TypeCheck;

// Move motion types by their "type" string.
class MotionRegistry : public TypeRegistry<MoveMotion>
{
public:
    MotionRegistry() : TypeRegistry({"motion", "motions"}) {}

    // dash, wave, projectile, burst, cone.
    static MotionRegistry withBuiltinMotions();
};

} // namespace pokemon_rpg
