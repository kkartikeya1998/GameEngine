#pragma once
#include <string>
#include "engine/render/Color.h"
#include "engine/render/RenderLayer.h"

namespace pokemon_rpg
{
struct TextRenderComponent {
    std::string text;
    engine::Color color = engine::Color::White;
    unsigned int characterSize = 16;
    engine::RenderLayer layer = engine::RenderLayer::ForegroundEffects;
};

} // namespace pokemon_rpg
