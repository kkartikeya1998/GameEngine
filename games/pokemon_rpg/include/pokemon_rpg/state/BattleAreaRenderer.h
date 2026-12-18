#pragma once
#include <array>

#include "engine/math/Rect.h"
#include "engine/render/CameraView.h"

namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
struct BattleArea;
struct BattleAreaConfig;

// Draws the running battle's area (group_battle G08, D140) in world space, in up
// to three parts, each left out if its colour is transparent:
//   - the fill, the whole area, and the line along the inside of its edge: on
//     the ground (RenderLayer::GroundDecoration), under shadows and creatures;
//   - the outside, everything in view beyond the area: over the creatures, under
//     the health bars and the aim marker. A dark one leaves only the area lit.
// A circle's parts are rings (RenderSystem::submitRing), a rectangle's are rects
// that don't overlap, so a colour with alpha is even (G09).
namespace BattleAreaRenderer
{
    // The radius of a circle around the area's centre that covers all of `view`;
    // 0 for a view without a size (there is no camera).
    float coveringRadius(const BattleArea &area, const engine::CameraView &view);

    // What lies in `outer` but not in `inner`: above it, below it, left and right
    // of it, without overlap. A part that isn't there has a side of 0. `inner` may
    // reach out of `outer` or miss it.
    std::array<engine::FloatRect, 4> frame(const engine::FloatRect &outer, const engine::FloatRect &inner);

    // Submits `area` with the look of `config`.
    void submit(engine::RenderSystem &renderSystem, const BattleArea &area, const engine::CameraView &view,
                const BattleAreaConfig &config);
}

} // namespace pokemon_rpg
