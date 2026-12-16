#include <exception>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/logging/FileSink.h"
#include "engine/logging/Logger.h"
#include "engine/utility/ExecutablePath.h"
#include "flappy/app/FlappyGame.h"
#include "flappy/app/FlappyLaunch.h"

using engine::Application;
using engine::executableDir;
using engine::FileSink;
using engine::Logger;
using engine::Result;

using flappy::FlappyConfig;
using flappy::FlappyGame;
using flappy::FlappyLaunch;

int main(int argc, char **argv)
{
    const std::vector<std::string> args(argv + (argc > 0 ? 1 : 0), argv + argc);
    Result<FlappyLaunch, std::string> launch = FlappyLaunch::parse(args, executableDir());
    if (!launch)
    {
        std::cerr << "Flappy: " << launch.error() << '\n';
        return 2;
    }

    Logger::addSink(std::make_unique<FileSink>(launch.value().logFile));
    try
    {
        FlappyConfig config;
        config.seed = std::random_device{}();
        Application app(std::make_unique<FlappyGame>(config, launch.value().assetRoot,
                                                     launch.value().exeDir / config.bestScoreFile));
        return app.run();
    }
    catch (const std::exception &e)
    {
        LOG_FATAL(e.what());
        return 1;
    }
}
