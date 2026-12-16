// Tests for GameConfig (pokemon_rpg/core/GameConfig.h), the single source of the
// game's tuning values (S05), and D2: a real 16:9 window at 1024x576.
#include <doctest/doctest.h>

#include "pokemon_rpg/core/GameConfig.h"

namespace pokemon_rpg
{
TEST_SUITE("GameConfig")
{
    TEST_CASE("defaults are a real 16:9 window of 8 x 4.5 tiles at 128 px")
    {
        const GameConfig config;
        CHECK(config.resolutionWidth == 1024u);
        CHECK(config.resolutionHeight == 576u);
        CHECK(config.resolutionWidth * 9 == config.resolutionHeight * 16);
        CHECK(config.tileSize == 128.f);
        CHECK(config.visibleTilesX() == doctest::Approx(8.f));
        CHECK(config.visibleTilesY() == doctest::Approx(4.5f));
    }

    TEST_CASE("the camera view is the window size in world pixels, so it has the window's aspect")
    {
        const GameConfig config;
        CHECK(config.cameraViewWidth() == doctest::Approx(1024.f));
        CHECK(config.cameraViewHeight() == doctest::Approx(1024.f * 9.f / 16.f));
    }

    TEST_CASE("visible tiles follow the tile size and resolution")
    {
        GameConfig config;
        config.tileSize = 64.f;
        CHECK(config.visibleTilesX() == doctest::Approx(16.f));
        CHECK(config.visibleTilesY() == doctest::Approx(9.f));
        CHECK(config.cameraViewWidth() == doctest::Approx(1024.f));
        CHECK(config.cameraViewHeight() == doctest::Approx(576.f));
    }

    TEST_CASE("the frame rate is capped at 60")
    {
        CHECK(GameConfig{}.frameRateLimit == 60u);
    }
}

} // namespace pokemon_rpg
