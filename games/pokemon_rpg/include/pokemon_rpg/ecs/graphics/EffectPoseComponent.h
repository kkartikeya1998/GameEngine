#pragma once
#include <cmath>
#include <numbers>

#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
// How the sprite of a move's effect stands: raised by z, and turned around its
// position. Runtime only: content can't name it. GameplayRenderer draws by it;
// a sprite without one isn't turned.
struct EffectPoseComponent
{
    float z = 0.f;         // world px
    float rotation = 0.f;  // degrees, clockwise on the screen, -90 to 90
    bool mirrored = false; // left to right, after the rotation
};

// The pose of art that points right for a unit vector `dir` (+y down, D160): on
// the right side it turns from straight up (-90) to straight down (90); one that
// goes left is the mirror image, so the art is never upside down.
inline EffectPoseComponent poseTowards(engine::Vec2f dir, float z)
{
    return {z, std::atan2(dir.y, std::abs(dir.x)) * 180.f / std::numbers::pi_v<float>, dir.x < 0.f};
}

} // namespace pokemon_rpg
