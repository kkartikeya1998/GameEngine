#pragma once
#include <cmath>

#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"

namespace pokemon_rpg
{
/// Where a text of the world starts: its left edge (world px), for an entity at
/// `x` whose text is drawn `width` px wide (RenderSystem::textWidth). `x` itself,
/// or for a centred text half of the width to its left, on a whole pixel.
inline float textLeft(const TextRenderComponent &text, float x, float width)
{
    return text.centred ? std::round(x - width / 2.f) : x;
}

} // namespace pokemon_rpg
