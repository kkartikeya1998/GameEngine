// Tests for RenderSystem (engine/render/RenderSystem.h). Only viewportSize
// for now (S05): UI lays out against it instead of compile-time constants.
// Uses a fake IRenderer and a 1x1 tile sheet written to the temp directory.
#include <doctest/doctest.h>

#include <filesystem>
#include <memory>
#include <string>

#include <SFML/Graphics/Image.hpp>

#include "engine/assets/metadata/RenderAssetMetadata.h"
#include "engine/assets/repositories/ComponentAssetRepository.h"
#include "engine/render/IRenderer.h"
#include "engine/render/RenderSystem.h"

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
}

TEST_SUITE("RenderSystem")
{
    TEST_CASE("viewportSize reports the renderer's screen-space size")
    {
        ComponentAssetRepository<RenderAssetMetadata> repository(
            nlohmann::json::object(), [](const std::string &id, const nlohmann::json &entry)
            { return RenderAssetMetadata::fromJson(id, entry, 16); });
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(sf::Vector2f{1024.f, 576.f}), repository,
                                  writeTileSheet(), 16);

        CHECK(renderSystem.viewportSize() == sf::Vector2f{1024.f, 576.f});
    }
}
