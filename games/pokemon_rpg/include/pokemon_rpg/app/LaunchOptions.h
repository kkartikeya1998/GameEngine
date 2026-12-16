#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "engine/utility/Result.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// LaunchOptions — where the game reads assets and writes its log (D10).
//
//   asset root: --assets <dir>, else the POKEMON_ASSETS environment variable,
//               else <exe dir>/assets
//   log file:   --log <path>,  else <exe dir>/game.log
// Both are made absolute at startup, so the working directory never matters.
// ---------------------------------------------------------------------------
struct LaunchOptions
{
    std::filesystem::path assetRoot;
    std::filesystem::path logFile;

    // args excludes the program name. envAssets is POKEMON_ASSETS (nullopt if
    // unset or empty). Err names the bad argument.
    [[nodiscard]] static engine::Result<LaunchOptions, std::string> parse(const std::vector<std::string> &args,
                                                                  const std::optional<std::string> &envAssets,
                                                                  const std::filesystem::path &exeDir);
};

} // namespace pokemon_rpg
