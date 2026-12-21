#include "pokemon_rpg/state/HudBar.h"

#include <algorithm>

#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"

namespace pokemon_rpg
{
using engine::Color;
using engine::FloatRect;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::Vec2f;

HudBar HudBar::at(Vec2f topLeft, Vec2f size, float borderWidth, float fraction)
{
    const Vec2f inside{topLeft.x + borderWidth, topLeft.y + borderWidth};
    return HudBar{FloatRect{topLeft, {size.x + 2.f * borderWidth, size.y + 2.f * borderWidth}},
                  FloatRect{inside, size},
                  FloatRect{inside, {std::clamp(fraction, 0.f, 1.f) * size.x, size.y}}};
}

void HudBar::submit(RenderSystem &renderSystem, Color borderColor, Color backgroundColor, Color fillColor,
                    float z) const
{
    // Same layer and z for every part: they draw in submission order.
    const auto rect = [&renderSystem, z](const FloatRect &r, Color color)
    {
        renderSystem.submitRect(RenderLayer::ScreenOverlay, z, r.position.x, r.position.y, r.size.x, r.size.y, color,
                                /*screenSpace=*/true);
    };
    if (border.size.x > background.size.x)
        rect(border, borderColor);
    rect(background, backgroundColor);
    if (fill.size.x > 0.f)
        rect(fill, fillColor);
}

} // namespace pokemon_rpg
