// Flappy's app layer: launch options, the best-score file, and FlappyGame's
// engine config and asset registration.
#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>

#include "HeadlessRenderer.h"
#include "engine/core/Application.h"
#include "engine/assets/AssetDatabase.h"
#include "flappy/app/FileBestScoreStore.h"
#include "flappy/app/FlappyGame.h"
#include "flappy/app/FlappyLaunch.h"
#include "flappy/content/FlappyTuning.h"

namespace flappy
{
using engine::Application;
using engine::AssetDatabase;
using engine::EngineConfig;
using engine::HeadlessRun;
using engine::Key;
using engine::Result;
using engine::WindowEvent;
using engine::headless;

namespace
{
    std::filesystem::path tempDir(const char *name)
    {
        auto dir = std::filesystem::temp_directory_path() / name;
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        return dir;
    }
}

TEST_SUITE("Flappy app")
{
    TEST_CASE("launch defaults are next to the exe")
    {
        const auto exe = tempDir("flappy_tests_exe");
        Result<FlappyLaunch, std::string> launch = FlappyLaunch::parse({}, exe);
        REQUIRE(launch);
        CHECK(launch.value().assetRoot == (exe / "flappy_assets").lexically_normal());
        CHECK(launch.value().logFile == (exe / "flappy.log").lexically_normal());
    }

    TEST_CASE("--assets and --log override the defaults and bad arguments are errors")
    {
        const auto exe = tempDir("flappy_tests_exe");
        Result<FlappyLaunch, std::string> launch = FlappyLaunch::parse({"--assets", "x", "--log", "y.log"}, exe);
        REQUIRE(launch);
        CHECK(launch.value().assetRoot.filename() == "x");
        CHECK(launch.value().logFile.filename() == "y.log");

        CHECK_FALSE(FlappyLaunch::parse({"--fast"}, exe));
        CHECK_FALSE(FlappyLaunch::parse({"--assets"}, exe));
    }

    TEST_CASE("the best-score file: missing or broken reads 0, a save reads back")
    {
        const auto dir = tempDir("flappy_tests_best");
        FileBestScoreStore store(dir / "best.txt");
        CHECK(store.load() == 0);

        store.save(12);
        CHECK(store.load() == 12);

        std::ofstream(dir / "best.txt") << "lots";
        CHECK(store.load() == 0);

        std::ofstream(dir / "best.txt") << "-4";
        CHECK(store.load() == 0);
    }

    TEST_CASE("FlappyGame: the window is the playfield")
    {
        const auto dir = tempDir("flappy_tests_game");
        FlappyConfig config;
        FlappyGame game(config, dir, dir / "best.txt");
        const EngineConfig engine = game.config();
        CHECK(engine.windowWidth == static_cast<unsigned int>(config.playfield.width));
        CHECK(engine.windowHeight == static_cast<unsigned int>(config.playfield.height));
        CHECK(engine.assetRoot == dir);
        CHECK(engine.windowTitle == "Blockwing");
    }

    TEST_CASE("FlappyGame registers the tuning section and loads tuning.json from the asset root")
    {
        const auto dir = tempDir("flappy_tests_game_assets");
        std::ofstream(dir / "tuning.json")
            << R"({"components": {"FlappyTuning": {"default": {"gravity": 1234}}}})";
        FlappyGame game(FlappyConfig{}, dir, dir / "best.txt");

        AssetDatabase assets(game.config());
        game.registerAssets(assets);
        assets.finalize();
        const FlappyTuning *tuning = assets.find<FlappyTuning>(FlappyTuning::DefaultId);
        REQUIRE(tuning != nullptr);
        CHECK(tuning->gravity == doctest::Approx(1234.f));
    }

    // The whole game through Application's loop, on a backend without a window (R15).
    TEST_CASE("FlappyGame runs headless: it draws every frame, takes a flap, and quits cleanly")
    {
        const auto dir = tempDir("flappy_tests_game_headless");
        std::ofstream(dir / "tuning.json") << R"({"components": {"FlappyTuning": {"default": {}}}})";
        HeadlessRun run;
        run.frames = 4;
        run.events[1] = {WindowEvent{WindowEvent::KeyPressed{Key::Space}}};
        run.events[2] = {WindowEvent{WindowEvent::KeyReleased{Key::Space}}};
        FlappyConfig config;
        {
            Application app(std::make_unique<FlappyGame>(config, dir, dir / "best.txt"), headless(run));
            CHECK(app.run() == 0); // the states' onExit and onShutdown ran without throwing
        }

        REQUIRE(run.presented == 4);
        CHECK(run.viewport == engine::Vec2f{config.playfield.width, config.playfield.height});
        for (std::size_t frame = 0; frame < 4; ++frame)
        {
            CAPTURE(frame);
            CHECK(run.rects[frame] + run.screenRects[frame] > 0); // the playfield's shapes
        }
    }
}

} // namespace flappy
