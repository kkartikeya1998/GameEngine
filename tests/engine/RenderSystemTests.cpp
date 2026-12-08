// Tests for RenderSystem (engine/render/RenderSystem.h): viewportSize (S05:
// UI lays out against it instead of compile-time constants) and the tile
// sheet going through the ResourceCache (S23).
// Uses a fake IRenderer and a 1x1 tile sheet written to the temp directory.
#include <doctest/doctest.h>

#include <filesystem>
#include <memory>
#include <string>

#include <SFML/Graphics/Image.hpp>

#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/assets/metadata/RenderAssetMetadata.h"
#include "engine/assets/repositories/ComponentAssetRepository.h"
#include "engine/render/IRenderer.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "engine/utility/EngineExceptions.h"

namespace
{
    class FixedViewportRenderer : public IRenderer
    {
    public:
        explicit FixedViewportRenderer(sf::Vector2f size) : size_(size) {}

        void clear() override {}
        void beginWorldView(const CameraView &) override {}
        void setDefaultView() override {}
        void drawEntity(const ResolvedSprite &, RenderAnchor) override {}
        void drawDebugRect(float, float, float, float) override {}
        void drawRect(float, float, float, float, sf::Color, bool) override {}
        void drawText(const sf::Text &) override {}
        sf::Vector2f viewportSize() const override { return size_; }
        void present() override {}
        bool isOpen() const override { return true; }
        std::optional<sf::Event> pollEvent() override { return std::nullopt; }

    private:
        sf::Vector2f size_;
    };

    std::filesystem::path writeTileSheet()
    {
        auto path = std::filesystem::temp_directory_path() / "engine_tests_render_tilesheet.png";
        sf::Image image(sf::Vector2u{1, 1}, sf::Color::White);
        REQUIRE(image.saveToFile(path));
        return path;
    }

    ComponentAssetRepository<RenderAssetMetadata> emptyRepository()
    {
        return ComponentAssetRepository<RenderAssetMetadata>(
            nlohmann::json::object(), [](const std::string &id, const nlohmann::json &entry)
            { return RenderAssetMetadata::fromJson(id, entry, 16); });
    }
}

TEST_SUITE("RenderSystem")
{
    TEST_CASE("viewportSize reports the renderer's screen-space size")
    {
        const auto repository = emptyRepository();
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(sf::Vector2f{1024.f, 576.f}), resources,
                                  repository, writeTileSheet(), 16);

        CHECK(renderSystem.viewportSize() == sf::Vector2f{1024.f, 576.f});
    }

    TEST_CASE("the tile sheet is loaded once, through the ResourceCache")
    {
        const auto repository = emptyRepository();
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        const auto sheet = writeTileSheet();
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(sf::Vector2f{16.f, 16.f}), resources,
                                  repository, sheet, 16);
        CHECK(resources.fileLoads() == 1);

        // The renderer's later lookup by path finds the atlas's texture.
        const TextureHandle handle = resources.texture(sheet.generic_string());
        CHECK_FALSE(resources.isPlaceholder(handle));
        CHECK(resources.fileLoads() == 1);
    }

    TEST_CASE("a tile sheet that doesn't load is a startup failure")
    {
        const auto repository = emptyRepository();
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        const auto missing = std::filesystem::temp_directory_path() / "engine_tests_no_such_tilesheet.png";
        std::filesystem::remove(missing);

        CHECK_THROWS_AS(RenderSystem(std::make_unique<FixedViewportRenderer>(sf::Vector2f{16.f, 16.f}), resources,
                                     repository, missing, 16),
                        AssetLoadException);
    }
}
