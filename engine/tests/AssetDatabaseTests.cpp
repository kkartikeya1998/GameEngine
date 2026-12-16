// Tests for AssetDatabase (engine/assets/AssetDatabase.h): finalize() parses
// every entry, runs the section validators, and reports every content error
// as "<file>:<id>: <Section>: <message>" in one AssetLoadException (S18).
// From S19: handles, and the link phase (ValidationContext::require). From
// S20: image references resolve under EngineConfig::assetRoot.
#include <doctest/doctest.h>

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "TempFolder.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/ValidationContext.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/core/EngineConfig.h"
#include "engine/utility/EngineExceptions.h"

namespace engine
{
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

    template <typename T>
    void sizeNotNegative(const T &value, ValidationContext &ctx)
    {
        if (value.size < 0)
            ctx.error("size must be >= 0");
    }
}

TEST_SUITE("AssetDatabase")
{
    TEST_CASE("valid content finalizes and every section is found")
    {
        AssetDatabase assets(EngineConfig{});
        assets.registerSection<Widget>("Widget");
        assets.registerSection<Gadget>("Gadget");
        nlohmann::json doc = {{"components", {{"Widget", {{"w", {{"size", 1}}}}}, {"Gadget", {{"g", {{"size", 2}}}}}}}};
        CHECK(finalizeError(assets, {{"a.json", doc}}) == "");
        CHECK(assets.find<Widget>("w") != nullptr);
        CHECK(assets.find<Gadget>("g") != nullptr);
        CHECK(assets.find<Widget>("g") == nullptr);
    }

    TEST_CASE("parse and validation errors are listed in one exception, by section then id, each with its file")
    {
        AssetDatabase assets(EngineConfig{});
        assets.registerSection<Widget>("Widget", &Widget::fromJson, &sizeNotNegative<Widget>);
        assets.registerSection<Gadget>("Gadget", &Gadget::fromJson, &sizeNotNegative<Gadget>);
        nlohmann::json first = {{"components",
                                 {{"Widget", {{"x", {{"size", -1}}}, {"nosize", nlohmann::json::object()}}},
                                  {"Gadget", {{"c", {{"size", -4}}}}}}}};
        nlohmann::json second = components("Gadget", {{"b", {{"size", -2}}}, {"a", {{"size", -3}}}});
        const std::string error = finalizeError(assets, {{"first.json", first}, {"dir/second.json", second}});
        CHECK(error.starts_with("AssetDatabase: 5 content errors:\n  first.json:nosize: Widget: "));
        CHECK(error.ends_with("\n  dir/second.json:a: Gadget: size must be >= 0"
                              "\n  dir/second.json:b: Gadget: size must be >= 0"
                              "\n  first.json:c: Gadget: size must be >= 0"
                              "\n  first.json:x: Widget: size must be >= 0"));
    }

    TEST_CASE("a duplicate id keeps the first entry, and the dropped one is not validated")
    {
        AssetDatabase assets(EngineConfig{});
        assets.registerSection<Widget>("Widget", &Widget::fromJson, &sizeNotNegative<Widget>);
        const std::string error =
            finalizeError(assets, {{"a.json", components("Widget", {{"dup", {{"size", 3}}}})},
                                   {"b.json", components("Widget", {{"dup", {{"size", -1}}}})}});
        CHECK(error == "");
        REQUIRE(assets.find<Widget>("dup") != nullptr);
        CHECK(assets.find<Widget>("dup")->size == 3);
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
        assets.registerSection<Widget>("Widget");
        nlohmann::json doc = components("Widget", {{"b", {{"size", 2}}}, {"a", {{"size", 1}}}});
        REQUIRE(finalizeError(assets, {{"a.json", doc}}) == "");

        const AssetHandle<Widget> a = assets.handle<Widget>("a");
        const AssetHandle<Widget> b = assets.handle<Widget>("b");
        REQUIRE(a.valid());
        REQUIRE(b.valid());
        CHECK(a != b);
        CHECK(&assets.get(a) == assets.find<Widget>("a"));
        CHECK(assets.get(b).size == 2);
        CHECK_FALSE(assets.handle<Widget>("missing").valid());
        CHECK_FALSE(AssetHandle<Widget>{}.valid());
    }

    TEST_CASE("a repository's forEach visits every entry once, in id order, with its id")
    {
        AssetDatabase assets(EngineConfig{});
        assets.registerSection<Widget>("Widget");
        nlohmann::json doc = components("Widget", {{"c", {{"size", 3}}}, {"a", {{"size", 1}}}, {"b", {{"size", 2}}}});
        REQUIRE(finalizeError(assets, {{"a.json", doc}}) == "");

        std::vector<std::pair<std::string, int>> seen;
        assets.repository<Widget>().forEach([&](const std::string &id, const Widget &widget)
                                            { seen.emplace_back(id, widget.size); });
        CHECK(seen == std::vector<std::pair<std::string, int>>{{"a", 1}, {"b", 2}, {"c", 3}});
    }

    TEST_CASE("idOf gives back the id a handle was made from")
    {
        AssetDatabase assets(EngineConfig{});
        assets.registerSection<Widget>("Widget");
        nlohmann::json doc = components("Widget", {{"b", {{"size", 2}}}, {"a", {{"size", 1}}}});
        REQUIRE(finalizeError(assets, {{"a.json", doc}}) == "");
        CHECK(assets.idOf(assets.handle<Widget>("a")) == "a");
        CHECK(assets.idOf(assets.handle<Widget>("b")) == "b");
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

    TEST_CASE("image references resolve under the asset root")
    {
        TempFolder root("asset_database_images");
        root.write("sprites/hero.png", "x");
        root.write("sheets/hero.sheet.json",
                   R"({"image": "assets://sprites/hero.png", "pixelsPerTile": 16, "frames": {}})");
        EngineConfig config;
        config.assetRoot = root.path();
        AssetDatabase assets(config);
        assets.loadFolder(root.path(), JsonMetadataSource{});
        REQUIRE(finalizeError(assets, {}) == "");

        const std::filesystem::path base = root.path().lexically_normal();
        REQUIRE(assets.find<Sheet>("hero") != nullptr);
        CHECK(assets.find<Sheet>("hero")->imagePath == (base / "sprites" / "hero.png").generic_string());
        CHECK(assets.resolver().resolve("assets://x.png") == base / "x.png");
    }

    TEST_CASE("an image that leaves the root or is missing is a content error of its file")
    {
        TempFolder root("asset_database_bad_images");
        root.write("sheets/gone.sheet.json", R"({"image": "assets://missing.png", "pixelsPerTile": 16, "frames": {}})");
        root.write("sheets/out.sheet.json", R"({"image": "assets://../hero.png", "pixelsPerTile": 16, "frames": {}})");
        EngineConfig config;
        config.assetRoot = root.path();
        AssetDatabase assets(config);
        assets.loadFolder(root.path(), JsonMetadataSource{});
        const std::string error = finalizeError(assets, {});
        CHECK(error.starts_with("AssetDatabase: 2 content errors:"));
        CHECK(error.find("/sheets/gone.sheet.json: image: names a missing file") != std::string::npos);
        CHECK(error.find("/sheets/out.sheet.json: image: 'assets://../hero.png' leaves the asset root") !=
              std::string::npos);
    }
}

} // namespace engine
