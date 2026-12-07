// Tests for AnimationAssetMetadata (engine/assets/metadata/AnimationAssetMetadata.h):
// parsing and the S03 guards in frameRect (no % 0, no throw without "down").
#include <doctest/doctest.h>

#include "engine/assets/metadata/AnimationAssetMetadata.h"
#include "engine/utility/EngineExceptions.h"

namespace
{
    nlohmann::json strip(nlohmann::json directions, int columns = 4, bool loop = true)
    {
        return {{"texture", "hero.png"}, {"frame_width", 16}, {"frame_height", 32},
                {"columns", columns},    {"loop", loop},      {"directions", std::move(directions)}};
    }
}

TEST_SUITE("AnimationAssetMetadata")
{
    TEST_CASE("fromJson reads the strip and its directions")
    {
        const nlohmann::json entry = strip({{"down", {{"start_index", 0}, {"frame_count", 4}}},
                                            {"up", {{"start_index", 4}, {"frame_count", 2}}}});
        AnimationAssetMetadata meta = AnimationAssetMetadata::fromJson("hero_walk", entry);

        CHECK(meta.name == "hero_walk");
        CHECK(meta.directions.size() == 2);
        CHECK(meta.directions.at("up").startIndex == 4);
        CHECK(meta.frameRect("up", 1) == sf::IntRect{{16, 32}, {16, 32}}); // index 5 -> row 1, col 1
        CHECK(meta.frameRect("down", 5) == sf::IntRect{{16, 0}, {16, 32}}); // loops: 5 % 4 = 1
    }

    TEST_CASE("fromJson throws AssetLoadException when directions is missing")
    {
        const nlohmann::json entry = {{"texture", "hero.png"}, {"frame_width", 16}};
        CHECK_THROWS_AS(AnimationAssetMetadata::fromJson("hero_walk", entry), AssetLoadException);
    }

    TEST_CASE("frameRect falls back to down for an unknown direction")
    {
        AnimationAssetMetadata meta = AnimationAssetMetadata::fromJson(
            "hero_walk", strip({{"down", {{"start_index", 2}, {"frame_count", 2}}}}));
        CHECK(meta.frameRect("left", 0) == meta.frameRect("down", 0));
    }

    TEST_CASE("frameRect without a down strip uses another strip instead of throwing")
    {
        AnimationAssetMetadata meta = AnimationAssetMetadata::fromJson(
            "hero_walk", strip({{"up", {{"start_index", 4}, {"frame_count", 2}}}}));
        CHECK(meta.frameRect("left", 0) == meta.frameRect("up", 0));
    }

    TEST_CASE("frameRect with no strips at all returns frame 0")
    {
        AnimationAssetMetadata meta = AnimationAssetMetadata::fromJson("hero_walk", strip(nlohmann::json::object()));
        CHECK(meta.frameRect("down", 3) == sf::IntRect{{0, 0}, {16, 32}});
    }

    TEST_CASE("frameRect treats frame_count 0 and columns 0 as 1")
    {
        AnimationAssetMetadata looping = AnimationAssetMetadata::fromJson(
            "a", strip({{"down", {{"start_index", 0}, {"frame_count", 0}}}}, /*columns=*/0));
        CHECK(looping.frameRect("down", 7) == sf::IntRect{{0, 0}, {16, 32}});

        AnimationAssetMetadata once = AnimationAssetMetadata::fromJson(
            "b", strip({{"down", {{"start_index", 0}, {"frame_count", 0}}}}, 4, /*loop=*/false));
        CHECK(once.frameRect("down", 7) == sf::IntRect{{0, 0}, {16, 32}});
    }
}
