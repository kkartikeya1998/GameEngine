#pragma once

#include <optional>

#include "engine/ecs/EntityID.h"
#include "engine/math/AABB.h"
#include "engine/math/Vec2.h"
#include "engine/render/Color.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// CatchEffect — a caught Pokemon is still seen for a moment (wild_pokemon WP09, D228):
// red, and going into the ball. It has left the world by then, at once; what is seen
// is a Picture of it in the frame it showed, with a LifetimeComponent, so it plays on
// where those do (GameSession::tickUnderOverlay) and a map change clears it.
// ---------------------------------------------------------------------------

// Marks the picture.
struct CaughtComponent
{
    engine::Vec2f into;     // the middle of the ball's picture (world px)
    float seconds = 0.f;    // how long it is seen
    engine::AABB footprint; // of the one it shows: its shadow's place and width
};

namespace CatchEffect
{
    inline constexpr engine::Color kColor{235, 45, 45};

    // How the picture is drawn now: this many times its size, moved by `shift` (world px).
    struct Pose
    {
        float scale = 1.f;
        engine::Vec2f shift;
    };

    // Makes the picture of `caught`, which goes into the point `into` within `seconds`.
    // Call it before the entity is destroyed. NullEntity, and nothing is made, for one
    // that isn't drawn, and without any time.
    engine::EntityID spawn(engine::Registry &registry, engine::EntityID caught, engine::Vec2f into, float seconds);

    // Of such a picture, by the life it has left: it starts slowly, so that it is seen
    // red in its size first. None for anybody else.
    std::optional<Pose> poseOf(const engine::Registry &registry, engine::EntityID id);
}

} // namespace pokemon_rpg
