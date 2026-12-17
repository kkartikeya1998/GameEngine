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

    TEST_CASE("with a floor the depth is in front of the floor's, and on the ground it is unchanged")
    {
        SpriteAssetComponent sprite("s", RenderLayer::Characters);
        sprite.sortOffset = -8.f;
        CHECK(spriteDepth(sprite, {5.f, 100.f}, Floor{}) == 92.f); // the ground: depth -inf
        CHECK(spriteDepth(sprite, {5.f, 100.f}, Floor{32.f, 120.f}) == 120.f + kFloorDepthStep); // over a box below it
        CHECK(spriteDepth(sprite, {5.f, 100.f}, Floor{32.f, 60.f}) == 92.f); // already in front of the box
    }
}

} // namespace pokemon_rpg
