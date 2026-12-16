// Tests for spriteDepth (pokemon_rpg/ecs/graphics/SpriteDepth.h).
#include <doctest/doctest.h>

#include "pokemon_rpg/ecs/graphics/SpriteDepth.h"

namespace pokemon_rpg
{
using engine::RenderLayer;
using engine::SpriteAssetComponent;

TEST_SUITE("SpriteDepth")
{
    TEST_CASE("the depth is the position's y, moved by the sort offset")
    {
        SpriteAssetComponent sprite("s", RenderLayer::Characters);
        CHECK(spriteDepth(sprite, {5.f, 100.f}) == 100.f);
        sprite.sortOffset = -8.f;
        CHECK(spriteDepth(sprite, {5.f, 100.f}) == 92.f);
    }
}

} // namespace pokemon_rpg
