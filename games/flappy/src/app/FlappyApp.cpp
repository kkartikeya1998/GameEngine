#include <format>
#include <fstream>
#include <optional>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/logging/Logger.h"
#include "engine/utility/EngineExceptions.h"
#include "flappy/app/FileBestScoreStore.h"
#include "flappy/app/FlappyGame.h"
#include "flappy/app/FlappyLaunch.h"
#include "flappy/content/FlappyTuning.h"
#include "flappy/state/FlappyStates.h"

namespace flappy
{
using engine::AssetDatabase;
using engine::AssetLoadException;
using engine::EngineConfig;
using engine::EngineServices;
using engine::FontHandle;
using engine::FrameTime;
using engine::IGameState;
using engine::JsonMetadataSource;
using engine::Result;

// ---- FileBestScoreStore --------------------------------------------------------

FileBestScoreStore::FileBestScoreStore(std::filesystem::path file) : file_(std::move(file))
{
}

int FileBestScoreStore::load()
{
    std::error_code ec;
    if (!std::filesystem::exists(file_, ec))
    {
        LOG_INFO(std::format("FileBestScoreStore: no best score yet ({})", file_.generic_string()));
        return 0;
    }
    std::ifstream in(file_);
    int best = 0;
    if (!(in >> best) || best < 0)
    {
        LOG_WARNING(std::format("FileBestScoreStore: can't read a best score from {} - starting at 0",
                                file_.generic_string()));
        return 0;
    }
    return best;
}

void FileBestScoreStore::save(int best)
{
    std::ofstream out(file_, std::ios::trunc);
    if (!(out << best << '\n'))
        LOG_WARNING(std::format("FileBestScoreStore: can't write {} - the best score is not saved",
                                file_.generic_string()));
}

// ---- FlappyLaunch --------------------------------------------------------------

Result<FlappyLaunch, std::string> FlappyLaunch::parse(const std::vector<std::string> &args,
                                                      const std::filesystem::path &exeDir)
{
    using R = Result<FlappyLaunch, std::string>;
    std::optional<std::filesystem::path> assets;
    std::optional<std::filesystem::path> log;

    for (std::size_t i = 0; i < args.size(); ++i)
    {
        const std::string &arg = args[i];
        std::optional<std::filesystem::path> *target = arg == "--assets" ? &assets : arg == "--log" ? &log : nullptr;
        if (!target)
            return R::Err("unknown argument '" + arg + "' (expected --assets <dir> or --log <path>)");
        if (i + 1 >= args.size() || args[i + 1].empty())
            return R::Err(arg + " needs a value");
        *target = std::filesystem::path(args[++i]);
    }

    FlappyLaunch launch;
    launch.exeDir = std::filesystem::absolute(exeDir).lexically_normal();
    launch.assetRoot = std::filesystem::absolute(assets ? *assets : exeDir / "flappy_assets").lexically_normal();
    launch.logFile = std::filesystem::absolute(log ? *log : exeDir / "flappy.log").lexically_normal();
    return R::Ok(std::move(launch));
}

// ---- FlappyGame ----------------------------------------------------------------

FlappyGame::FlappyGame(FlappyConfig config, std::filesystem::path assetRoot, std::filesystem::path bestScoreFile)
    : config_(std::move(config)),
      assetRoot_(std::move(assetRoot)),
      random_(config_.seed),
      store_(std::move(bestScoreFile)),
      score_(store_)
{
    LOG_INFO(std::format("FlappyGame: asset root {}, random seed {}, best {}", assetRoot_.generic_string(),
                         config_.seed, score_.best()));
}

EngineConfig FlappyGame::Config() const
{
    EngineConfig config;
    config.windowTitle = config_.windowTitle;
    config.windowWidth = static_cast<unsigned int>(config_.playfield.width);
    config.windowHeight = static_cast<unsigned int>(config_.playfield.height);
    config.frameRateLimit = config_.frameRateLimit;
    config.fixedHz = config_.fixedHz;
    config.assetRoot = assetRoot_;
    return config;
}

void FlappyGame::RegisterAssets(AssetDatabase &assets)
{
    assets.registerSection<FlappyTuning>(FlappyTuning::Section, &FlappyTuning::fromJson, &FlappyTuning::validate);
    JsonMetadataSource json;
    assets.loadFile(assets.resolver().resolve(config_.tuningFile), json);
    // Application calls assets.finalize() after this returns.
}

std::unique_ptr<IGameState> FlappyGame::CreateInitialState(EngineServices engine)
{
    const FlappyTuning *tuning = engine.assets.find<FlappyTuning>(FlappyTuning::DefaultId);
    if (!tuning)
        throw AssetLoadException(std::format("{}: no {} entry '{}'", config_.tuningFile, FlappyTuning::Section,
                                             FlappyTuning::DefaultId));
    const FontHandle font = engine.resources.font(config_.uiFont);
    return FlappyStates::makePlay(FlappyContext{engine, config_, *tuning, random_, events_, score_, font});
}

void FlappyGame::OnFrameEnd(const FrameTime &)
{
    events_.dispatch();
}

} // namespace flappy
