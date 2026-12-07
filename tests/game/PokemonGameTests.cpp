// Tests for PokemonGame (game/core/PokemonGame.h): the engine config is
// derived from GameConfig (S05). Config() opens no window.
#include <doctest/doctest.h>

#include "game/core/PokemonGame.h"

TEST_SUITE("PokemonGame")
{
    TEST_CASE("Config derives the engine config from GameConfig")
    {
        PokemonGame game;
        const GameConfig &config = game.config();
        const EngineConfig engine = game.Config();

        CHECK(engine.windowTitle == config.windowTitle);
        CHECK(engine.windowWidth == config.resolutionWidth);
        CHECK(engine.windowHeight == config.resolutionHeight);
        CHECK(engine.frameRateLimit == config.frameRateLimit);
        CHECK(engine.tileSize == static_cast<int>(config.tileSize));
        CHECK(engine.windowWidth == 1024u);
        CHECK(engine.windowHeight == 576u);
    }
}
