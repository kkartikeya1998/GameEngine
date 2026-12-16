#pragma once
#include <string>
#include "engine/render/Color.h"
#include "engine/render/RenderLayer.h"

struct TextRenderComponent {
    std::string text;
    Color color = Color::White;
    unsigned int characterSize = 16;
    RenderLayer layer = RenderLayer::ForegroundEffects;
};