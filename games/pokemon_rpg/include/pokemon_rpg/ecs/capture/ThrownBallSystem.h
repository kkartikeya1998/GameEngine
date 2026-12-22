#pragma once
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/ecs/capture/ThrownBallComponent.h"

namespace engine { class Registry; }
namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{
class INavigationQuery;
struct CaptureConfig;
struct DropBounceConfig;

// ---------------------------------------------------------------------------
// ThrownBallSystem — a thrown ball's way (wild_pokemon WP08, D213, D227):
//   - Flying: a parabola from the thrower's middle to the aim, higher the farther
//     it goes. The first Pokemon but the thrower whose volume it touches stops
//     it, and so do a wall, the edge of the map or of a battle's field, and a
//     solid thing as high as it flies (MovePath). It passes over what is lower.
//   - Falling: from there, or from the end of its arc, down to the ground, where
//     it bounces as a dropped item does after its first landing (DropBounce).
//     Meanwhile it rolls to where it will lie: there, or if the player can't walk
//     there the nearest place where they can (FreeSpot, as DropService's drops).
// When it lies still its ThrownBallComponent is gone; a ball with somebody in it lies
// there for kCaughtRest more. Pure: no events, no statics. Whether a Pokemon that is
// hit is caught is CaptureService's to say.
// ---------------------------------------------------------------------------
namespace ThrownBallSystem
{
    // A ball that was stopped by a Pokemon in this step.
    struct Hit
    {
        engine::EntityID ball;
        engine::EntityID target;
    };

    // How long a ball with a caught Pokemon in it is seen once it lies still, in seconds.
    inline constexpr float kCaughtRest = 0.5f;

    // The side of the cube the ball is, in tiles.
    inline constexpr float kSizeTiles = 0.2f;

    // The ball that `thrower`, who has a position, throws at `aim` (world px, a point
    // of the picture). An aim on a Pokemon's body means the Pokemon, not the ground
    // behind it: the arc ends in its middle. One farther than `config.range` is cut to it.
    ThrownBallComponent launch(const engine::Registry &registry, engine::EntityID thrower, engine::Vec2f aim,
                               const CaptureConfig &config, float tileSize);

    // Moves every thrown ball (with a PositionComponent) on by `dt`. None flies out of `limits`.
    // Who was hit: each ball falls off them, unless the caller holds it (`hold`).
    [[nodiscard]] std::vector<Hit> update(engine::Registry &registry, const INavigationQuery &navigation,
                                          const engine::SpatialIndex &spatial, const engine::FloatRect &limits,
                                          const DropBounceConfig &bounce, float tileSize, float dt);
}

} // namespace pokemon_rpg
