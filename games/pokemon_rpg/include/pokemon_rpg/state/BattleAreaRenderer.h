#pragma once
#include "engine/render/CameraView.h"

namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
struct BattleArea;
struct BattleAreaConfig;

// Draws the running battle's area (group_battle G08, D140) in world space, as up
// to three rings (RenderSystem::submitRing), each left out if its colour is
// transparent:
//   - the fill, the whole circle, and the line along the inside of its edge: on
//     the ground (RenderLayer::GroundDecoration), under shadows and creatures;
//   - the outside, everything in view beyond the circle: over the creatures, under
//     the health bars and the aim marker. A dark one leaves only the area lit.
namespace BattleAreaRenderer
{
    // The radius of a circle around the area's centre that covers all of `view`;
    // 0 for a view without a size (there is no camera).
    float coveringRadius(const BattleArea &area, const engine::CameraView &view);

    // Submits `area` with the look of `config`.
    void submit(engine::RenderSystem &renderSystem, const BattleArea &area, const engine::CameraView &view,
                const BattleAreaConfig &config);
}

} // namespace pokemon_rpg
