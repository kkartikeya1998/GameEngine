#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "engine/utility/Result.h"

namespace flappy
{
// ---------------------------------------------------------------------------
// FlappyLaunch — where Flappy reads assets and writes its log and best score.
//
//   asset root: --assets <dir>, else <exe dir>/flappy_assets
//   log file:   --log <path>,  else <exe dir>/flappy.log
//   best score: <exe dir>/<FlappyConfig::bestScoreFile>
// All made absolute, so the working directory never matters. (The RPG has
// its own LaunchOptions in game/app; the engine has none.)
// ---------------------------------------------------------------------------
struct FlappyLaunch
{
    std::filesystem::path assetRoot;
    std::filesystem::path logFile;
    std::filesystem::path exeDir;

    // args excludes the program name. Err names the bad argument.
    [[nodiscard]] static engine::Result<FlappyLaunch, std::string> parse(const std::vector<std::string> &args,
                                                                 const std::filesystem::path &exeDir);
};

} // namespace flappy
