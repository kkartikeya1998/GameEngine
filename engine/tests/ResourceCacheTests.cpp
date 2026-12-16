// Tests for ResourceCache (engine/resources/ResourceCache.h): each file is read
// once whatever reference names it, and a file that doesn't load becomes the
// shared placeholder without being read again. Textures are 1x1 images
// written to a temp directory used as the asset root. No font file ships with
// the tests, so fonts are only tested for the failure path.
#include <doctest/doctest.h>

#include <filesystem>

#include <SFML/Graphics/Image.hpp>

#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/resources/ResourceCache.h"

namespace engine
{
namespace
{
    std::filesystem::path makeRoot()
    {
        const auto root = std::filesystem::temp_directory_path() / "engine_tests_resource_cache";
        std::filesystem::remove_all(root);
        std::filesystem::create_directories(root / "textures");
        for (const char *name : {"a.png", "b.png"})
        {
            sf::Image image(sf::Vector2u{1, 1}, sf::Color::White);
            REQUIRE(image.saveToFile(root / "textures" / name));
        }
        return root;
    }
}

TEST_SUITE("ResourceCache")
{
    TEST_CASE("a texture is loaded once and every request returns the same handle")
    {
        FileSystemAssetResolver resolver(makeRoot());
        ResourceCache cache(resolver);

        const TextureHandle first = cache.texture("assets://textures/a.png");
        const TextureHandle again = cache.texture("assets://textures/a.png");

        CHECK(first.valid());
        CHECK(first == again);
        CHECK(cache.fileLoads() == 1);
        CHECK_FALSE(cache.isPlaceholder(first));
        CHECK(cache.textureSize(first) == Vec2u{1, 1});
    }

    TEST_CASE("references that resolve to the same file share one texture")
    {
        const auto root = makeRoot();
        FileSystemAssetResolver resolver(root);
        ResourceCache cache(resolver);

        const TextureHandle scheme = cache.texture("assets://textures/a.png");
        const TextureHandle relative = cache.texture("textures\\a.png");
        const TextureHandle absolute = cache.texture((root / "textures" / "a.png").generic_string());

        CHECK(scheme == relative);
        CHECK(scheme == absolute);
        CHECK(cache.fileLoads() == 1);
    }

    TEST_CASE("different files get different handles")
    {
        FileSystemAssetResolver resolver(makeRoot());
        ResourceCache cache(resolver);

        const TextureHandle a = cache.texture("assets://textures/a.png");
        const TextureHandle b = cache.texture("assets://textures/b.png");

        CHECK_FALSE(a == b);
        CHECK(cache.fileLoads() == 2);
    }

    TEST_CASE("a missing texture is the placeholder and is not read again")
    {
        FileSystemAssetResolver resolver(makeRoot());
        ResourceCache cache(resolver);

        const TextureHandle missing = cache.texture("assets://textures/missing.png");
        const TextureHandle again = cache.texture("assets://textures/missing.png");
        const TextureHandle other = cache.texture("assets://textures/also_missing.png");

        CHECK(cache.isPlaceholder(missing));
        CHECK(missing == again);
        CHECK(missing == other); // one shared placeholder
        CHECK(cache.fileLoads() == 2); // one read per file, none per repeat
        CHECK(cache.textureSize(missing) == Vec2u{32, 32});
    }

    TEST_CASE("a missing font is the empty placeholder and is not read again")
    {
        FileSystemAssetResolver resolver(makeRoot());
        ResourceCache cache(resolver);

        const FontHandle missing = cache.font("assets://fonts/missing.ttf");
        const FontHandle again = cache.font("assets://fonts/missing.ttf");

        CHECK(missing.valid());
        CHECK(cache.isPlaceholder(missing));
        CHECK(missing == again);
        CHECK(cache.fileLoads() == 1);
    }

    TEST_CASE("a default handle is invalid and never a placeholder")
    {
        FileSystemAssetResolver resolver(makeRoot());
        ResourceCache cache(resolver);
        (void)cache.texture("assets://textures/missing.png");

        CHECK_FALSE(TextureHandle{}.valid());
        CHECK_FALSE(FontHandle{}.valid());
        CHECK_FALSE(cache.isPlaceholder(TextureHandle{}));
    }

    TEST_CASE("textWidth is 0 for an invalid handle, the placeholder font and empty text")
    {
        FileSystemAssetResolver resolver(makeRoot());
        ResourceCache cache(resolver);
        const FontHandle missing = cache.font("assets://fonts/missing.ttf");
        CHECK(cache.textWidth(FontHandle{}, "Hello", 24) == 0.f);
        CHECK(cache.textWidth(missing, "Hello", 24) == 0.f);
        CHECK(cache.textWidth(missing, "", 24) == 0.f);
    }
}

} // namespace engine
