#pragma once

#include <string>

#include "engine/math/Vec2.h"
#include "engine/render/Color.h"
#include "engine/resources/ResourceHandles.h"

namespace engine
{
// What the renderer needs to draw one line of text. Plain data: the backend
// builds its own text object at draw time from the cache's font (D34).
struct ResolvedText
{
    FontHandle font;
    std::string text;
    Vec2f position;               // top-left, world or screen pixels
    unsigned int characterSize = 16;
    Color color = Color::White;
};

} // namespace engine
