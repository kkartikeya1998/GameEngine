#pragma once
#include "pokemon_rpg/ui/UILayout.h"
#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
// Stateless conversion of a UILayout into absolute screen-space pixels.
// Pure function: same layout + bounds always produce the same UIRect.
// Callers resolve against the current viewport (RenderSystem::viewportSize,
// see viewportBounds), not against compile-time constants.
namespace UILayoutResolver
{
    inline UIRect viewportBounds(engine::Vec2f viewportSize)
    {
        return UIRect{0.f, 0.f, viewportSize.x, viewportSize.y};
    }

    inline UIRect resolve(const UILayout &layout, UIRect screenBounds)
    {
        UIRect rect;

        // Size first — anchoring math needs it for Center/Right/Bottom.
        if (layout.size.mode == UISizeMode::Percent)
        {
            rect.width = screenBounds.width * layout.size.value.x;
            rect.height = screenBounds.height * layout.size.value.y;
        }
        else // Fixed
        {
            rect.width = layout.size.value.x;
            rect.height = layout.size.value.y;
        }

        switch (layout.h)
        {
            case HorizontalAnchor::Left:
                rect.x = screenBounds.x;
                break;
            case HorizontalAnchor::Center:
                rect.x = screenBounds.x + (screenBounds.width - rect.width) * 0.5f;
                break;
            case HorizontalAnchor::Right:
                rect.x = screenBounds.x + screenBounds.width - rect.width;
                break;
        }

        switch (layout.v)
        {
            case VerticalAnchor::Top:
                rect.y = screenBounds.y;
                break;
            case VerticalAnchor::Center:
                rect.y = screenBounds.y + (screenBounds.height - rect.height) * 0.5f;
                break;
            case VerticalAnchor::Bottom:
                rect.y = screenBounds.y + screenBounds.height - rect.height;
                break;
        }

        rect.x += layout.offset.x;
        rect.y += layout.offset.y;

        return rect;
    }
}

} // namespace pokemon_rpg
