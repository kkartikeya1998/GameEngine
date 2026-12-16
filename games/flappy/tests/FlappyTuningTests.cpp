// FlappyTuning (flappy/content): parsing, defaults, the validator, and the
// section loading through the engine's AssetDatabase like any content.
#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/utility/EngineExceptions.h"
#include "flappy/content/FlappyTuning.h"

namespace flappy
{
using engine::AssetDatabase;
using engine::AssetLoadException;
using engine::Color;
using engine::EngineConfig;
using engine::JsonMetadataSource;
using engine::ValidationContext;

namespace
{
    using json = nlohmann::json;

    std::vector<std::string> errorsOf(const FlappyTuning &tuning)
    {
        ValidationContext ctx("tuning.json", FlappyTuning::Section, FlappyTuning::DefaultId);
        FlappyTuning::validate(tuning, ctx);
        return ctx.errors();
    }

    bool anyContains(const std::vector<std::string> &errors, const std::string &text)
    {
        for (const std::string &e : errors)
            if (e.find(text) != std::string::npos)
                return true;
        return false;
    }

    std::filesystem::path writeFile(const std::string &name, const json &content)
    {
        auto path = std::filesystem::temp_directory_path() / name;
        std::ofstream(path) << content.dump();
        return path;
    }
}

TEST_SUITE("FlappyTuning")
{
    TEST_CASE("an empty entry keeps every default, and the defaults are valid")
    {
        const FlappyTuning t = FlappyTuning::fromJson("default", json::object());
        CHECK(t.gravity == doctest::Approx(FlappyTuning{}.gravity));
        CHECK(t.pipe == FlappyTuning{}.pipe);
        CHECK(errorsOf(t).empty());
    }

    TEST_CASE("numbers and colours are read")
    {
        const FlappyTuning t = FlappyTuning::fromJson(
            "default", json{{"gravity", 1000}, {"rampEvery", 3}, {"birdColor", {1, 2, 3}}, {"textColor", {4, 5, 6, 7}}});
        CHECK(t.gravity == doctest::Approx(1000.f));
        CHECK(t.rampEvery == 3);
        CHECK(t.bird == Color{1, 2, 3, 255});
        CHECK(t.text == Color{4, 5, 6, 7});
    }

    TEST_CASE("a bad colour or a wrong type is a parse error")
    {
        CHECK_THROWS(FlappyTuning::fromJson("default", json{{"pipeColor", {1, 2}}}));
        CHECK_THROWS(FlappyTuning::fromJson("default", json{{"pipeColor", {1, 2, 300}}}));
        CHECK_THROWS(FlappyTuning::fromJson("default", json{{"gravity", "heavy"}}));
        CHECK_THROWS(FlappyTuning::fromJson("default", json::array()));
    }

    TEST_CASE("the validator reports each broken rule")
    {
        FlappyTuning t;
        t.gravity = 0.f;
        CHECK(anyContains(errorsOf(t), "gravity must be > 0"));

        t = FlappyTuning{};
        t.gapMin = t.gapStart + 1.f;
        CHECK(anyContains(errorsOf(t), "gapMin"));

        t = FlappyTuning{};
        t.speedMax = t.speedStart - 1.f;
        CHECK(anyContains(errorsOf(t), "speedMax"));

        t = FlappyTuning{};
        t.rampEvery = 0;
        CHECK(anyContains(errorsOf(t), "rampEvery"));

        t = FlappyTuning{};
        t.gapMin = t.birdSize;
        CHECK(anyContains(errorsOf(t), "larger than birdSize"));

        t = FlappyTuning{};
        t.gapMargin = -1.f;
        CHECK(anyContains(errorsOf(t), "gapMargin"));
    }

    TEST_CASE("the section loads through the AssetDatabase, and a bad entry fails finalize")
    {
        const auto register_ = [](AssetDatabase &assets)
        { assets.registerSection<FlappyTuning>(FlappyTuning::Section, &FlappyTuning::fromJson, &FlappyTuning::validate); };
        JsonMetadataSource source;

        {
            AssetDatabase assets{EngineConfig{}};
            register_(assets);
            assets.loadFile(writeFile("flappy_tests_tuning.json",
                                      json{{"components", {{"FlappyTuning", {{"default", {{"flapSpeed", 400}}}}}}}}),
                            source);
            assets.finalize();
            const FlappyTuning *t = assets.find<FlappyTuning>(FlappyTuning::DefaultId);
            REQUIRE(t != nullptr);
            CHECK(t->flapSpeed == doctest::Approx(400.f));
        }
        {
            AssetDatabase assets{EngineConfig{}};
            register_(assets);
            assets.loadFile(writeFile("flappy_tests_tuning_bad.json",
                                      json{{"components", {{"FlappyTuning", {{"default", {{"rampEvery", 0}}}}}}}}),
                            source);
            CHECK_THROWS_AS(assets.finalize(), AssetLoadException);
        }
    }
}

} // namespace flappy
