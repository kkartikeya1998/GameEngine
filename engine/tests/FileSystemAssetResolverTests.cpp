// Tests for FileSystemAssetResolver (engine/assets/FileSystemAssetResolver.h):
// asset references ("assets://x" or plain) resolve under one root (S20, D10).
#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "engine/assets/FileSystemAssetResolver.h"

namespace engine
{
namespace
{
    // An absolute root that exists on every platform's path syntax.
    std::filesystem::path testRoot()
    {
        return std::filesystem::absolute("resolver-root");
    }

    // A real root holding textures/a.png, for check().
    std::filesystem::path rootWithFile()
    {
        const auto root = std::filesystem::temp_directory_path() / "engine_tests_resolver_check";
        std::filesystem::create_directories(root / "textures");
        std::ofstream(root / "textures" / "a.png") << "x";
        return root;
    }
}

TEST_SUITE("FileSystemAssetResolver")
{
    TEST_CASE("assets:// and plain references both resolve under the root")
    {
        FileSystemAssetResolver resolver(testRoot());
        CHECK(resolver.resolve("assets://textures/a.png") == testRoot() / "textures" / "a.png");
        CHECK(resolver.resolve("textures/a.png") == testRoot() / "textures" / "a.png");
    }

    TEST_CASE("backslashes are separators")
    {
        FileSystemAssetResolver resolver(testRoot());
        const std::string reference = std::string("assets://textures") + '\\' + "sub" + '\\' + "a.png";
        CHECK(resolver.resolve(reference) == testRoot() / "textures" / "sub" / "a.png");
    }

    TEST_CASE("the result is normalized")
    {
        FileSystemAssetResolver resolver(testRoot());
        CHECK(resolver.resolve("assets://textures/./x/../a.png") == testRoot() / "textures" / "a.png");
    }

    TEST_CASE("an absolute reference is returned as is")
    {
        FileSystemAssetResolver resolver(testRoot());
        const std::filesystem::path elsewhere = std::filesystem::absolute("elsewhere/a.png");
        CHECK(resolver.resolve(elsewhere.generic_string()) == elsewhere.lexically_normal());
    }

    TEST_CASE("with an empty root a relative reference stays relative")
    {
        FileSystemAssetResolver resolver({});
        CHECK(resolver.resolve("assets://a.png") == std::filesystem::path("a.png"));
        CHECK(resolver.resolve("creature-walk.png") == std::filesystem::path("creature-walk.png"));
    }

    TEST_CASE("check accepts an existing file inside the root and names a missing one")
    {
        const auto root = rootWithFile();
        FileSystemAssetResolver resolver(root);
        CHECK_FALSE(resolver.check("assets://textures/a.png").has_value());
        CHECK_FALSE(resolver.check("textures/sub/../a.png").has_value()); // ".." that stays inside
        CHECK(resolver.check("assets://textures/b.png") ==
              "names a missing file: " + (root.lexically_normal() / "textures" / "b.png").generic_string());
    }

    TEST_CASE("check rejects a reference that leaves the root")
    {
        const auto root = rootWithFile();
        FileSystemAssetResolver resolver(root);
        CHECK(resolver.check("assets://../outside.png") == "'assets://../outside.png' leaves the asset root");
        CHECK(resolver.check("textures/../../x.png") == "'textures/../../x.png' leaves the asset root");
        const std::string elsewhere = std::filesystem::absolute("elsewhere/a.png").generic_string();
        CHECK(resolver.check(elsewhere) == "'" + elsewhere + "' leaves the asset root");
        // An absolute path inside the root is fine.
        CHECK_FALSE(resolver.check((root / "textures" / "a.png").generic_string()).has_value());
    }

    TEST_CASE("resolveChecked throws the problem and with an empty root checks nothing")
    {
        FileSystemAssetResolver resolver(rootWithFile());
        CHECK_THROWS_WITH(resolver.resolveChecked("../x.png", "texture"), "texture '../x.png' leaves the asset root");

        FileSystemAssetResolver unrooted({});
        CHECK_FALSE(unrooted.check("../missing.png").has_value());
        CHECK(unrooted.resolveChecked("missing.png", "texture") == std::filesystem::path("missing.png"));
    }
}

} // namespace engine
