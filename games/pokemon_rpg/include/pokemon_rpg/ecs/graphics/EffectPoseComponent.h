#pragma once
#include <cmath>
#include <numbers>

#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
// Which part of an effect's sprite is drawn: all of it, or only what is above or below a
// level line. A ring around someone is two sprites, its back behind them and its front
// before them, as a sprite has one depth (D167).
enum class EffectPart { Whole, Above, Below };

// How the sprite of a move's effect stands: raised by z, and stretched,
// turned and mirrored around its position. Runtime only: content can't name it. GameplayRenderer draws by it;
// a sprite without one is drawn plain.
struct EffectPoseComponent
{
    float z = 0.f;         // world px
    float rotation = 0.f;  // degrees, clockwise on the screen, -90 to 90
    bool mirrored = false; // left to right, after the rotation
    float stretchX = 1.f;  // times its own width, before the rotation
    EffectPart part = EffectPart::Whole;
    float cut = 0.f;       // where the line is: world px above the raised position
};

// The pose of art that points right for a unit vector `dir` (+y down, D160): on
// the right side it turns from straight up (-90) to straight down (90); one that
// goes left is the mirror image, so the art is never upside down.
inline EffectPoseComponent poseTowards(engine::Vec2f dir, float z)
{
    return {.z = z,
            .rotation = std::atan2(dir.y, std::abs(dir.x)) * 180.f / std::numbers::pi_v<float>,
            .mirrored = dir.x < 0.f};
}

} // namespace pokemon_rpg
