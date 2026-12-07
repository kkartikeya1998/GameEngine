#include "engine/core/Application.h"
#include "engine/logging/Logger.h"
#include "engine/logging/ConsoleSink.h"
#include "engine/logging/FileSink.h"
#include "game/core/PokemonGame.h"

#include <stdexcept>

int main()
{
    // Logger::AddSink(std::make_unique<ConsoleSink>());
    Logger::AddSink(std::make_unique<FileSink>(std::filesystem::path(PROJECT_ROOT) / "game.log"));
    try
    {
        PokemonGame game;     // declared first: owns services the states reference, so it outlives app
        Application app(game);
        app.Run();
        return 0;
    }
    catch (const std::exception &e)
    {
        LOG_FATAL(e.what());
        return 1;
    }
}
