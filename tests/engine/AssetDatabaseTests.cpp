// Tests for AssetDatabase (engine/assets/AssetDatabase.h): finalize() parses
// every entry, runs the section validators, and reports every content error
// as "<file>:<id>: <Section>: <message>" in one AssetLoadException (S18).
// From S19: handles, and the link phase (ValidationContext::require, archetype
// references and registered archetype fields). From S20: texture references
// resolve under EngineConfig::assetRoot.
#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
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

    // A real asset root holding hero.png and sprites/hero.png.
    std::filesystem::path rootWithTextures()
    {
        const auto root = std::filesystem::temp_directory_path() / "engine_tests_asset_root";
        std::filesystem::create_directories(root / "sprites");
        std::ofstream(root / "hero.png") << "x";
        std::ofstream(root / "sprites" / "hero.png") << "x";
        return root;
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

    // Was AnimationSystemTests "a packed-strip clip with frame_duration 0 does\n    // not hang" (S03): the strip is now rejected before it can be played.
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

    TEST_CASE("handle and get reach the entry find returns, and an unknown id gives an invalid handle")
    {
        AssetDatabase assets(EngineConfig{});
        nlohmann::json doc = components("Collision", {{"b", {{"width", 2}}}, {"a", {{"width", 1}}}});
        REQUIRE(finalizeError(assets, {{"a.json", doc}}) == "");

        const AssetHandle<CollisionAssetMetadata> a = assets.handle<CollisionAssetMetadata>("a");
        const AssetHandle<CollisionAssetMetadata> b = assets.handle<CollisionAssetMetadata>("b");
        REQUIRE(a.valid());
        REQUIRE(b.valid());
        CHECK(a != b);
        CHECK(&assets.get(a) == assets.findCollision("a"));
        CHECK(assets.get(b).data.width == doctest::Approx(2.f));
        CHECK_FALSE(assets.handle<CollisionAssetMetadata>("missing").valid());
        CHECK_FALSE(AssetHandle<CollisionAssetMetadata>{}.valid());
    }

    TEST_CASE("require reports an unknown id as unknown <Section> in field, and accepts a known one")
    {
        AssetDatabase assets(EngineConfig{});
        assets.registerSection<Gadget>("Gadget");
        assets.registerSection<Widget>("Widget", &Widget::fromJson,
                                       [](const Widget &w, ValidationContext &ctx)
                                       {
                                           (void)ctx.require<Gadget>("g" + std::to_string(w.size), "gadget");
                                       });
        nlohmann::json doc = {{"components",
                               {{"Gadget", {{"g1", {{"size", 1}}}}},
                                {"Widget", {{"ok", {{"size", 1}}}, {"typo", {{"size", 2}}}}}}}};
        CHECK(finalizeError(assets, {{"c.json", doc}}) ==
              "AssetDatabase: 1 content error:\n  c.json:typo: Widget: unknown Gadget 'g2' in field 'gadget'");
    }

    TEST_CASE("an entry that failed to parse still counts as present for references to it")
    {
        AssetDatabase assets(EngineConfig{});
        assets.registerSection<Gadget>("Gadget");
        assets.registerSection<Widget>("Widget", &Widget::fromJson,
                                       [](const Widget &, ValidationContext &ctx)
                                       { (void)ctx.require<Gadget>("broken", "gadget"); });
        nlohmann::json doc = {{"components",
                               {{"Gadget", {{"broken", nlohmann::json::object()}}},
                                {"Widget", {{"w", {{"size", 1}}}}}}}};
        const std::string error = finalizeError(assets, {{"c.json", doc}});
        CHECK(error.starts_with("AssetDatabase: 1 content error:\n  c.json:broken: Gadget: "));
    }

    TEST_CASE("a typo in an archetype's render, collision or animation reference fails the load")
    {
        AssetDatabase assets(EngineConfig{});
        nlohmann::json doc = {{"components",
                               {{"Animation", {{"hero_walk", kGoodAnimation}}},
                                {"Collision", {{"box", {{"width", 1}}}}},
                                {"Render", {{"hero", {{"texture", "hero.png"}}}}}}},
                              {"archetypes",
                               {{"good", {{"render", "hero"}, {"collision", "box"}, {"animation", "hero"}}},
                                {"typos", {{"render", "heor"}, {"collision", "bx"}, {"animation", "hero_walk"}}}}}};
        CHECK(finalizeError(assets, {{"a.json", doc}}) ==
              "AssetDatabase: 3 content errors:"
              "\n  a.json:typos: archetypes: unknown Render 'heor' in field 'render'"
              "\n  a.json:typos: archetypes: unknown Collision 'bx' in field 'collision'"
              "\n  a.json:typos: archetypes: unknown Animation set 'hero_walk' in field 'animation'");
    }

    TEST_CASE("an archetype field nobody registered fails the load, and a registered one is checked by its link")
    {
        AssetDatabase assets(EngineConfig{});
        assets.registerSection<Gadget>("Gadget");
        assets.registerArchetypeField("gadget", [](const std::string &value, ValidationContext &ctx)
                                      { (void)ctx.require<Gadget>(value, "gadget"); });
        nlohmann::json doc = {{"components", {{"Gadget", {{"g", {{"size", 1}}}}}}},
                              {"archetypes",
                               {{"good", {{"gadget", "g"}}},
                                {"bad", {{"gadget", "h"}, {"giftGadget", "g"}}}}}};
        CHECK(finalizeError(assets, {{"a.json", doc}}) ==
              "AssetDatabase: 2 content errors:"
              "\n  a.json:bad: archetypes: unknown Gadget 'h' in field 'gadget'"
              "\n  a.json:bad: archetypes: unknown field 'giftGadget'");
    }

    TEST_CASE("Render and Animation texture references resolve under the asset root")
    {
        EngineConfig config;
        config.assetRoot = rootWithTextures();
        AssetDatabase assets(config);
        nlohmann::json doc = {{"components",
                               {{"Animation", {{"hero_walk", kGoodAnimation}}}, // "hero.png"
                                {"Render", {{"hero", {{"texture", "assets://sprites/hero.png"}}}}}}}};
        REQUIRE(finalizeError(assets, {{"a.json", doc}}) == "");

        const std::filesystem::path root = config.assetRoot.lexically_normal();
        CHECK(assets.findRender("hero")->RenderData.texturePath == (root / "sprites" / "hero.png").generic_string());
        CHECK(assets.findAnimation("hero_walk")->texturePath == (root / "hero.png").generic_string());
        CHECK(assets.resolver().resolve("assets://x.png") == root / "x.png");
    }

    TEST_CASE("a texture that leaves the root or is missing is a content error of its entry")
    {
        EngineConfig config;
        config.assetRoot = rootWithTextures();
        AssetDatabase assets(config);
        nlohmann::json walk = kGoodAnimation;
        walk["texture"] = "assets://missing.png";
        nlohmann::json doc = {{"components",
                               {{"Animation", {{"hero_walk", walk}}},
                                {"Render", {{"hero", {{"texture", "assets://../hero.png"}}}}}}}};
        CHECK(finalizeError(assets, {{"a.json", doc}}) ==
              "AssetDatabase: 2 content errors:"
              "\n  a.json:hero_walk: Animation: texture names a missing file: " +
                  (config.assetRoot.lexically_normal() / "missing.png").generic_string() +
              "\n  a.json:hero: Render: texture 'assets://../hero.png' leaves the asset root");
    }
}
