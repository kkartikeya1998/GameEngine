// Tests for SpeciesPicture (pokemon_rpg/state/SpeciesPicture.h, wild_pokemon WP11):
// where the picture of a Pokemon without an entity is drawn, and how large. That
// every species has one is in ShippedContentTests.
#include <doctest/doctest.h>

#include "TestSession.h"
#include "engine/math/Rect.h"
#include "pokemon_rpg/state/SpeciesPicture.h"

namespace pokemon_rpg
{
using engine::AnimationSet;
using engine::IntRect;
using engine::ResolvedSprite;

namespace
{
    // As a Pokemon's "idle": 32 x 40, one row of two frames for each direction.
    AnimationSet::Clip clip()
    {
        AnimationSet::Clip clip;
        clip.imagePath = "idle.png";
        clip.frameSize = {32, 40};
        clip.durations = {0.5f, 0.5f};
        clip.columns = 2;
        for (int row = 0; row < static_cast<int>(clip.firstFrames.size()); ++row)
            clip.firstFrames[static_cast<std::size_t>(row)] = 2 * row;
        return clip;
    }
}

TEST_SUITE("SpeciesPicture")
{
    TEST_CASE("a picture looks down, with its feet where they are asked to be")
    {
        const ResolvedSprite sprite = SpeciesPicture::place(clip(), -14.f, {100.f, 200.f}, 60.f);
        CHECK(sprite.texturePath == "idle.png");
        CHECK(sprite.textureRect == IntRect{{0, 0}, {32, 40}}); // the first row is down
        CHECK(sprite.renderScale == SpeciesPicture::kScale);
        CHECK(sprite.x == 100.f);
        CHECK(sprite.y == doctest::Approx(200.f + 14.f * SpeciesPicture::kScale)); // the frame ends below the feet
    }

    TEST_CASE("a clip's own offset moves the picture as it does in the world")
    {
        AnimationSet::Clip moved = clip();
        moved.offset = {2.f, 4.f};
        const ResolvedSprite sprite = SpeciesPicture::place(moved, -14.f, {100.f, 200.f}, 60.f);
        CHECK(sprite.x == doctest::Approx(100.f + 2.f * SpeciesPicture::kScale));
        CHECK(sprite.y == doctest::Approx(200.f + 18.f * SpeciesPicture::kScale));
    }

    TEST_CASE("one too tall for its room is drawn smaller")
    {
        AnimationSet::Clip tall = clip();
        tall.frameSize = {96, 104};
        const ResolvedSprite sprite = SpeciesPicture::place(tall, -44.f, {100.f, 200.f}, 54.f);
        CHECK(sprite.renderScale == doctest::Approx(0.9f)); // 60 px above the feet
        CHECK(sprite.y - 104.f * sprite.renderScale == doctest::Approx(200.f - 54.f));
    }

    TEST_CASE("a species without a form, or with one that has no animation, has no picture")
    {
        const TestSession session{TestSession::kEvolutions};
        CHECK_FALSE(SpeciesPicture::of(session.content, session.assets, "bulbasaur", {}, 54.f).has_value());
        CHECK_FALSE(SpeciesPicture::of(session.content, session.assets, "moth", {}, 54.f).has_value());
    }
}

} // namespace pokemon_rpg
