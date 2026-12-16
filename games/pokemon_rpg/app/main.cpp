#include "engine/core/Application.h"
#include "engine/logging/Logger.h"
#include "engine/logging/ConsoleSink.h"
#include "engine/logging/FileSink.h"
#include "engine/utility/ExecutablePath.h"
#include "pokemon_rpg/app/LaunchOptions.h"
#include "pokemon_rpg/app/PokemonGame.h"

#include <cstdlib>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using engine::Application;
using engine::executableDir;
using engine::FileSink;
using engine::Logger;
using engine::Result;

using pokemon_rpg::LaunchOptions;
using pokemon_rpg::PokemonGame;

int main(int argc, char **argv)
{
    // Where assets and the log live (D10): nothing depends on the working directory.
    const std::vector<std::string> args(argv + (argc > 0 ? 1 : 0), argv + argc);
    const char *envAssets = std::getenv("POKEMON_ASSETS");
    Result<LaunchOptions, std::string> options =
        LaunchOptions::parse(args, envAssets ? std::optional<std::string>(envAssets) : std::nullopt, executableDir());
    if (!options)
    {
        std::cerr << "PokemonProject: " << options.error() << '\n';
        return 2;
    }

    // Logger::AddSink(std::make_unique<ConsoleSink>());
    Logger::AddSink(std::make_unique<FileSink>(options.value().logFile));
    try
    {
        Application app(std::make_unique<PokemonGame>(options.value().assetRoot));
        return app.Run();
    }
    catch (const std::exception &e)
    {
        LOG_FATAL(e.what());
        return 1;
    }
}
