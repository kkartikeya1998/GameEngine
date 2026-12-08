// Tests for AssetDatabase (engine/assets/AssetDatabase.h): finalize() parses
// every entry, runs the section validators, and reports every content error
// as "<file>:<id>: <Section>: <message>" in one AssetLoadException (S18).
#include <doctest/doctest.h>

#include <filesystem>
#include <map>
#include <memory>
#include <string>

#include "engine/assets/AssetDatabase.h"
#include "engine/assets/ValidationContext.h"
#include "engine/core/EngineConfig.h"
#include "engine/utility/EngineExceptions.h"

namespace
{
    // Serves in-memory JSON documents by path, so each entry has a source
    // file without touching the file system.
    class InMemorySource : public IMetadataSource
    {
    public:
        explicit InMemorySource(std::map<std::string, nlohmann::json> docs) : docs_(std::move(docs)) {}
        Result<nlohmann::json, AssetError> load(const std::filesystem::path &path) const override
        {
            return Result<nlohmann::json, AssetError>::Ok(docs_.at(path.generic_string()));
        }

    private:
        std::map<std::string, nlohmann::json> docs_;
    };

    // Loads the documents in path order and finalizes; returns the
    // AssetLoadException message, or "" when finalize() succeeded.
    std::string finalizeError(AssetDatabase &assets, const std::map<std::string, nlohmann::json> &docs)
    {
        InMemorySource source{docs};
        for (const auto &[path, doc] : docs)
            assets.loadFile(path, source);
        try
        {
            assets.finalize();
        }
        catch (const AssetLoadException &e)
        {
            return e.what();
        }
        return "";
    }

    nlohmann::json components(const char *section, nlohmann::json entries)
    {
        return {{"components", {{section, std::move(entries)}}}};
    }

    const nlohmann::json kGoodAnimation = {
        {"texture", "hero.png"},
        {"frame_width", 16},
        {"frame_height", 16},
        {"columns", 4},
        {"frame_duration", 0.1},
        {"directions", {{"down", {{"start_index", 0}, {"frame_count", 4}}}}}};

    // A game-style section type, registered by the tests themselves.
    struct Widget
    {
        int size = 0;
        static Widget fromJson(const std::string &, const nlohmann::json &entry) { return {entry.at("size").get<int>()}; }
    };
    struct Gadget
    {
        int size = 0;
        static Gadget fromJson(const std::string &, const nlohmann::json &entry) { return {entry.at("size").get<int>()}; }
    };
}

TEST_SUITE("AssetDatabase")
{
    TEST_CASE("valid content finalizes and every section is found")
    {
        AssetDatabase assets(EngineConfig{});
        nlohmann::json doc = {{"components",
                               {{"Animation", {{"hero_walk", kGoodAnimation}}},
                                {"Collision", {{"box", {{"width", 0}, {"height", 0}}}}},
                                {"Render", {{"hero", {{"texture", "hero.png"}, {"w", 0}, {"h", 0}}}}}}}};
        CHECK(finalizeError(assets, {{"a.json", doc}}) == "");
        CHECK(assets.findAnimation("hero_walk") != nullptr);
        CHECK(assets.findCollision("box") != nullptr); // a 0x0 box is allowed
        CHECK(assets.findRender("hero") != nullptr);   // so is a 0x0 render rect
    }

    TEST_CASE("every engine validation error is listed in one exception, by section then id")
    {
        AssetDatabase assets(EngineConfig{});
        nlohmann::json badAnimation = {{"frame_duration", 0.0},
                                       {"frame_width", 0},
                                       {"frame_height", 16},
                                       {"columns", 0},
                                       {"directions", {{"up", {{"start_index", -1}, {"frame_count", 0}}}}}};
        nlohmann::json doc = {{"components",
                               {{"Animation", {{"bad", badAnimation}, {"good", kGoodAnimation}}},
                                {"Collision", {{"neg", {{"width", -1}, {"height", 2}}}}},
                                {"Render", {{"neg", {{"w", -4}, {"h", 4}, {"tile_size", 0}, {"scale", 0}}}}}}}};

        CHECK(finalizeError(assets, {{"a.json", doc}}) ==
              "AssetDatabase: 10 content errors:"
              "\n  a.json:bad: Animation: frame_duration must be > 0 (got 0)"
              "\n  a.json:bad: Animation: frame_width and frame_height must be > 0 (got 0x16)"
              "\n  a.json:bad: Animation: columns must be > 0 (got 0)"
              "\n  a.json:bad: Animation: directions must include \"down\" (the fallback strip)"
              "\n  a.json:bad: Animation: directions.up.frame_count must be > 0 (got 0)"
              "\n  a.json:bad: Animation: directions.up.start_index must be >= 0 (got -1)"
              "\n  a.json:neg: Collision: width and height must be >= 0 (got -1x2)"
              "\n  a.json:neg: Render: w and h must be >= 0 (got -4x4)"
              "\n  a.json:neg: Render: tile_size must be > 0 (got 0)"
              "\n  a.json:neg: Render: scale must be > 0 (got 0)");
    }

    // Was AnimationSystemTests "a packed-strip clip with frame_duration 0 does
    // not hang" (S03): the strip is now rejected before it can be played.
    TEST_CASE("a packed strip with frame_duration 0 is rejected at load")
    {
        AssetDatabase assets(EngineConfig{});
        nlohmann::json strip = kGoodAnimation;
        strip["frame_duration"] = 0.0;
        CHECK(finalizeError(assets, {{"a.json", components("Animation", {{"hero_walk", strip}})}}) ==
              "AssetDatabase: 1 content error:\n  a.json:hero_walk: Animation: frame_duration must be > 0 (got 0)");
    }

    TEST_CASE("an entry whose parser throws is reported with its file and id, next to the validation errors")
    {
        AssetDatabase assets(EngineConfig{});
        nlohmann::json doc = {{"components",
                               {{"Animation", {{"noDirections", {{"frame_width", 16}}}}},
                                {"Collision", {{"neg", {{"width", -1}, {"height", 0}}}}}}}};
        const std::string error = finalizeError(assets, {{"b.json", doc}});
        CHECK(error.starts_with("AssetDatabase: 2 content errors:"));
        CHECK(error.find("\n  b.json:noDirections: Animation: Animation 'noDirections': missing required object "
                         "'directions'") != std::string::npos);
        CHECK(error.find("\n  b.json:neg: Collision: width and height must be >= 0 (got -1x0)") != std::string::npos);
    }

    TEST_CASE("each error names the file its entry came from")
    {
        AssetDatabase assets(EngineConfig{});
        const std::string error = finalizeError(
            assets, {{"first.json", components("Collision", {{"x", {{"width", -1}}}})},
                     {"dir/second.json", components("Collision", {{"y", {{"height", -2}}}})}});
        CHECK(error.find("\n  first.json:x: Collision:") != std::string::npos);
        CHECK(error.find("\n  dir/second.json:y: Collision:") != std::string::npos);
    }

    TEST_CASE("a duplicate id keeps the first entry, and the dropped one is not validated")
    {
        AssetDatabase assets(EngineConfig{});
        const std::string error =
            finalizeError(assets, {{"a.json", components("Collision", {{"dup", {{"width", 3}}}})},
                                   {"b.json", components("Collision", {{"dup", {{"width", -1}}}})}});
        CHECK(error == "");
        REQUIRE(assets.findCollision("dup") != nullptr);
        CHECK(assets.findCollision("dup")->data.width == doctest::Approx(3.f));
    }

    TEST_CASE("a registered validator runs on every parsed entry, and a section without one accepts anything")
    {
        AssetDatabase assets(EngineConfig{});
        assets.registerSection<Widget>(
            "Widget", &Widget::fromJson,
            [](const Widget &w, ValidationContext &ctx)
            {
                if (w.size < 0)
                    ctx.error("size must be >= 0");
                if (w.size < -10)
                    ctx.error("size is far too small");
            });
        assets.registerSection<Gadget>("Gadget");

        nlohmann::json doc = {{"components",
                               {{"Widget", {{"ok", {{"size", 1}}}, {"neg", {{"size", -1}}}, {"tiny", {{"size", -11}}}}},
                                {"Gadget", {{"neg", {{"size", -1}}}}}}}};
        CHECK(finalizeError(assets, {{"c.json", doc}}) ==
              "AssetDatabase: 3 content errors:"
              "\n  c.json:neg: Widget: size must be >= 0"
              "\n  c.json:tiny: Widget: size must be >= 0"
              "\n  c.json:tiny: Widget: size is far too small");
    }

    TEST_CASE("a custom parser that throws is reported like a validation error")
    {
        AssetDatabase assets(EngineConfig{});
        assets.registerSection<Widget>("Widget", &Widget::fromJson);
        const std::string error =
            finalizeError(assets, {{"c.json", components("Widget", {{"nosize", nlohmann::json::object()}})}});
        CHECK(error.starts_with("AssetDatabase: 1 content error:\n  c.json:nosize: Widget: "));
        CHECK(error.find("size") != std::string::npos); // the json exception names the missing key
    }
}
