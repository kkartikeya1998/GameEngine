// Tests for RenderSystem (engine/render/RenderSystem.h): viewportSize (S05:
// UI lays out against it instead of compile-time constants), the tile sheet
// going through the ResourceCache (S23), and draw data reaching the backend
// as engine types with resolved handles (S24).
// Uses a fake IRenderer and a 1x1 tile sheet written to the temp directory.
#include <doctest/doctest.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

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
    // What the fake backend was asked to draw.
    struct Drawn
    {
        std::vector<ResolvedSprite> sprites;
        std::vector<ResolvedText> texts;
        std::vector<Color> rectColors;
    };

    class FixedViewportRenderer : public IRenderer
    {
    public:
        explicit FixedViewportRenderer(Vec2f size, Drawn *drawn = nullptr) : size_(size), drawn_(drawn) {}

        void clear() override {}
        void beginWorldView(const CameraView &) override {}
        void setDefaultView() override {}
        void drawEntity(const ResolvedSprite &sprite, RenderAnchor) override
        {
            if (drawn_)
                drawn_->sprites.push_back(sprite);
        }
        void drawDebugRect(float, float, float, float) override {}
        void drawRect(float, float, float, float, Color color, bool) override
        {
            if (drawn_)
                drawn_->rectColors.push_back(color);
        }
        void drawText(const ResolvedText &text) override
        {
            if (drawn_)
                drawn_->texts.push_back(text);
        }
        Vec2f viewportSize() const override { return size_; }
        void present() override {}
        bool isOpen() const override { return true; }
        std::optional<WindowEvent> pollEvent() override { return std::nullopt; }

    private:
        Vec2f size_;
        Drawn *drawn_; // the test's record outlives the RenderSystem that owns this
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
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{1024.f, 576.f}), resources,
                                  repository, writeTileSheet(), 16);

        CHECK(renderSystem.viewportSize() == Vec2f{1024.f, 576.f});
    }

    TEST_CASE("the tile sheet is loaded once, through the ResourceCache")
    {
        const auto repository = emptyRepository();
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        const auto sheet = writeTileSheet();
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}), resources,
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

        CHECK_THROWS_AS(RenderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}), resources,
                                     repository, missing, 16),
                        AssetLoadException);
    }

    TEST_CASE("a sprite submitted with a texture path reaches the backend with the cache's handle")
    {
        const auto repository = emptyRepository();
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        const auto sheet = writeTileSheet();
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources,
                                  repository, sheet, 16);

        ResolvedSprite sprite{sheet.generic_string(), IntRect{{0, 0}, {1, 1}}, 16, 1.f, 3.f, 4.f};
        renderSystem.beginFrame();
        renderSystem.submit(RenderLayer::Characters, 0.f, sprite, RenderAnchor::TopLeft);
        renderSystem.endFrame();

        REQUIRE(drawn.sprites.size() == 1);
        CHECK(drawn.sprites[0].texture == resources.texture(sheet.generic_string()));
        CHECK(drawn.sprites[0].textureRect == IntRect{{0, 0}, {1, 1}});
        CHECK(resources.fileLoads() == 1); // the atlas's load, shared
    }

    TEST_CASE("text and rects are stored as data and drawn with their font handle and colour")
    {
        const auto repository = emptyRepository();
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources,
                                  repository, writeTileSheet(), 16);
        const FontHandle font = resources.font("no_such_font.ttf"); // the placeholder is a valid handle

        renderSystem.beginFrame();
        renderSystem.submitText(RenderLayer::UI, 0.f, font, "hello", 5.f, 6.f, 20u, Color::Yellow, true);
        renderSystem.submitRect(RenderLayer::UI, -1.f, 0.f, 0.f, 4.f, 4.f, Color(1, 2, 3, 4), true);
        renderSystem.endFrame();

        REQUIRE(drawn.texts.size() == 1);
        CHECK(drawn.texts[0].font == font);
        CHECK(drawn.texts[0].text == "hello");
        CHECK(drawn.texts[0].position == Vec2f{5.f, 6.f});
        CHECK(drawn.texts[0].characterSize == 20u);
        CHECK(drawn.texts[0].color == Color::Yellow);
        REQUIRE(drawn.rectColors.size() == 1);
        CHECK(drawn.rectColors[0] == Color(1, 2, 3, 4));
    }
}
