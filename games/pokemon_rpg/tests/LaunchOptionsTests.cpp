// Tests for LaunchOptions (pokemon_rpg/app/LaunchOptions.h): where the asset root and
// the log file come from (S20, D10). Nothing here touches the file system.
#include <doctest/doctest.h>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "pokemon_rpg/app/LaunchOptions.h"

namespace pokemon_rpg
{
using engine::Result;

namespace
{
    const std::filesystem::path kExeDir = std::filesystem::absolute("exe-dir");

    LaunchOptions parseOk(const std::vector<std::string> &args, const std::optional<std::string> &env = std::nullopt)
    {
        Result<LaunchOptions, std::string> parsed = LaunchOptions::parse(args, env, kExeDir);
        REQUIRE(parsed);
        return parsed.value();
    }

    std::string parseError(const std::vector<std::string> &args)
    {
        Result<LaunchOptions, std::string> parsed = LaunchOptions::parse(args, std::nullopt, kExeDir);
        REQUIRE_FALSE(parsed);
        return parsed.error();
    }
}

TEST_SUITE("LaunchOptions")
{
    TEST_CASE("by default assets and the log are next to the executable")
    {
        const LaunchOptions options = parseOk({});
        CHECK(options.assetRoot == kExeDir / "assets");
        CHECK(options.logFile == kExeDir / "game.log");
    }

    TEST_CASE("POKEMON_ASSETS overrides the default, and --assets overrides both")
    {
        const std::filesystem::path env = std::filesystem::absolute("from-env");
        const std::filesystem::path cli = std::filesystem::absolute("from-cli");
        CHECK(parseOk({}, env.string()).assetRoot == env);
        CHECK(parseOk({"--assets", cli.string()}, env.string()).assetRoot == cli);
        CHECK(parseOk({}, std::string()).assetRoot == kExeDir / "assets"); // set but empty: ignored
    }

    TEST_CASE("--log sets the log file, and relative paths become absolute")
    {
        const LaunchOptions options = parseOk({"--log", "logs/run.log", "--assets", "content"});
        CHECK(options.logFile == std::filesystem::absolute("logs/run.log").lexically_normal());
        CHECK(options.assetRoot == std::filesystem::absolute("content").lexically_normal());
        CHECK(options.assetRoot.is_absolute());
    }

    TEST_CASE("an unknown argument or a missing value is an error")
    {
        CHECK(parseError({"--fullscreen"}).find("--fullscreen") != std::string::npos);
        CHECK(parseError({"--assets"}) == "--assets needs a value");
    }
}

} // namespace pokemon_rpg
