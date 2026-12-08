// Tests for FileSystemAssetResolver (engine/assets/FileSystemAssetResolver.h):
// asset references ("assets://x" or plain) resolve under one root (S20, D10).
#include <doctest/doctest.h>

#include <filesystem>
#include <string>

#include "engine/assets/FileSystemAssetResolver.h"

namespace
{
    // An absolute root that exists on every platform's path syntax.
    std::filesystem::path testRoot()
    {
        return std::filesystem::absolute("resolver-root");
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
}
