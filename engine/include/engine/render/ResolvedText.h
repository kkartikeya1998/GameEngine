#pragma once

#include <string>

#include "engine/math/Vec2.h"
#include "engine/render/Color.h"
#include "engine/resources/ResourceHandles.h"

namespace engine
{
// A line around the letters, outside them: `thickness` px wide, 0 for none.
// It doesn't move the text or change its measured width.
struct TextOutline
{
    float thickness = 0.f;
    Color color = Color::Black;

    friend constexpr bool operator==(const TextOutline &, const TextOutline &) = default;
};

// What the renderer needs to draw one line of text. Plain data: the backend
// builds its own text object at draw time from the cache's font (D34).
struct ResolvedText
{
    FontHandle font;
    std::string text;
    Vec2f position;               // top-left, world or screen pixels
    unsigned int characterSize = 16;
    Color color = Color::White;
    TextOutline outline;
    float stretchX = 1.f;         // times its width, from its left edge; its outline too
};

} // namespace engine
