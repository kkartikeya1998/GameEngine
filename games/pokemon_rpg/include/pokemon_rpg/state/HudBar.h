#pragma once
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "engine/render/Color.h"

namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
// A bar of the HUD (group_battle G06), in screen px: an outline, the full bar
// inside it, and a fill from the left.
struct HudBar
{
    engine::FloatRect border;     // the outline: the background grown by the border's width on every side
    engine::FloatRect background; // the full bar
    engine::FloatRect fill;       // left-aligned inside the background

    // A bar of `size` with an outline `borderWidth` wide, whose outer top left
    // is `topLeft`. `fraction` is clamped to 0..1.
    static HudBar at(engine::Vec2f topLeft, engine::Vec2f size, float borderWidth, float fraction);

    // Submits it in screen space on RenderLayer::ScreenOverlay at `z`, outline first;
    // no outline when it has no width, no fill when that is empty.
    void submit(engine::RenderSystem &renderSystem, engine::Color borderColor, engine::Color backgroundColor,
                engine::Color fillColor, float z = 0.f) const;
};

} // namespace pokemon_rpg
