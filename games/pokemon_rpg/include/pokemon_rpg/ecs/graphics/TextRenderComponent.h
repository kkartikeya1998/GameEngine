#pragma once
#include <string>
#include "engine/render/Color.h"
#include "engine/render/RenderLayer.h"

namespace pokemon_rpg
{
// What sets a text off from the ground behind it: nothing, its shadow a pixel to the
// right and below, or a dark border of a pixel all round (which covers the shadow's place).
enum class TextEdge { None, Shadow, Border };

// A line of text in the world. Its entity's position is the text's top left,
// or the middle of its top if it is centred (TextPlacement.h).
struct TextRenderComponent {
    std::string text;
    engine::Color color = engine::Color::White;
    unsigned int characterSize = 16;
    engine::RenderLayer layer = engine::RenderLayer::ForegroundEffects;
    bool centred = false;
    TextEdge edge = TextEdge::None; // fades with the text
    float stretchX = 1.f;           // times its width; its height stays
};

} // namespace pokemon_rpg
