#include "pokemon_rpg/app/LaunchOptions.h"

namespace pokemon_rpg
{
using engine::Result;

Result<LaunchOptions, std::string> LaunchOptions::parse(const std::vector<std::string> &args,
                                                         const std::optional<std::string> &envAssets,
                                                         const std::filesystem::path &exeDir)
{
    using R = Result<LaunchOptions, std::string>;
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

    LaunchOptions options;
    if (assets)
        options.assetRoot = *assets;
    else if (envAssets && !envAssets->empty())
        options.assetRoot = *envAssets;
    else
        options.assetRoot = exeDir / "assets";
    options.logFile = log ? *log : exeDir / "game.log";

    options.assetRoot = std::filesystem::absolute(options.assetRoot).lexically_normal();
    options.logFile = std::filesystem::absolute(options.logFile).lexically_normal();
    return R::Ok(std::move(options));
}

} // namespace pokemon_rpg
