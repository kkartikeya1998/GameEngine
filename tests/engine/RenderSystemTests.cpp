// Tests for RenderSystem (engine/render/RenderSystem.h): viewportSize (S05:
// UI lays out against it instead of compile-time constants), the tile sheet
// going through the ResourceCache (S23), and draw data reaching the backend
// as engine types with resolved handles (S24).
// Uses a fake IRenderer and a 1x1 tile sheet written to the temp directory.
#include <doctest/doctest.h>

#include <filesystem>
#include <format>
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
        std::vector<SpriteDraw> sprites;
        std::vector<ResolvedText> texts;
        std::vector<Color> rectColors;
        std::vector<std::string> calls; // every draw and view switch, in order
    };

    class FixedViewportRenderer : public IRenderer
    {
    public:
        explicit FixedViewportRenderer(Vec2f size, Drawn *drawn = nullptr) : size_(size), drawn_(drawn) {}

        void clear() override {}
        void beginWorldView(const CameraView &) override {}
        void setDefaultView() override
        {
            if (drawn_)
                drawn_->calls.push_back("view:screen");
        }
        void drawSprite(const SpriteDraw &sprite) override
        {
            if (drawn_)
            {
                drawn_->sprites.push_back(sprite);
                drawn_->calls.push_back(std::format("sprite:{}", sprite.position.x));
            }
        }
        void drawDebugRect(float x, float, float, float) override
        {
            if (drawn_)
                drawn_->calls.push_back(std::format("debug:{}", x));
        }
        void drawRect(float x, float, float, float, Color color, bool) override
        {
            if (drawn_)
            {
                drawn_->rectColors.push_back(color);
                drawn_->calls.push_back(std::format("rect:{}", x));
            }
        }
        void drawText(const ResolvedText &text) override
        {
            if (drawn_)
            {
                drawn_->texts.push_back(text);
                drawn_->calls.push_back("text:" + text.text);
            }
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
        return ComponentAssetRepository<RenderAssetMetadata>(std::unordered_map<std::string, RenderAssetMetadata>{});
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

    TEST_CASE("no tile sheet: nothing is loaded, tiles are skipped, other draws still work")
    {
        const auto repository = emptyRepository();
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources,
                                  repository, std::filesystem::path{}, 16);
        CHECK(resources.fileLoads() == 0);

        renderSystem.beginFrame();
        renderSystem.submitTile(0, 0, TileDrawInfo{});
        renderSystem.submitTile(1, 0, TileDrawInfo{});
        renderSystem.submitRect(RenderLayer::Background, 0.f, 3.f, 0.f, 1.f, 1.f, Color::Red);
        renderSystem.endFrame();

        CHECK(drawn.sprites.empty());
        REQUIRE(drawn.rectColors.size() == 1);
        CHECK(drawn.rectColors[0] == Color::Red);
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
    TEST_CASE("draws reach the backend sorted: world by layer and z, then debug, then screen")
    {
        const auto repository = emptyRepository();
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        const auto sheet = writeTileSheet();
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources,
                                  repository, sheet, 16);
        const FontHandle font = resources.font("no_such_font.ttf");
        auto sprite = [&](float x) { return ResolvedSprite{sheet.generic_string(), IntRect{{0, 0}, {1, 1}}, 16, 1.f, x, 0.f}; };

        renderSystem.beginFrame();
        renderSystem.submitText(RenderLayer::UI, 0.f, font, "ui", 0.f, 0.f, 10u, Color::White, true);
        renderSystem.submitRect(RenderLayer::UI, 0.f, 1.f, 0.f, 1.f, 1.f, Color::Black, true); // same (layer, z): before text
        renderSystem.submitDebugRect(2.f, 0.f, 1.f, 1.f);
        renderSystem.submit(RenderLayer::Characters, 20.f, sprite(3.f), RenderAnchor::CenterBottom);
        renderSystem.submit(RenderLayer::Characters, 10.f, sprite(4.f), RenderAnchor::CenterBottom);
        renderSystem.submit(RenderLayer::Terrain, 99.f, sprite(5.f), RenderAnchor::TopLeft);
        renderSystem.submit(RenderLayer::Characters, 10.f, sprite(6.f), RenderAnchor::CenterBottom); // tie: after 4
        renderSystem.endFrame();

        const std::vector<std::string> expected{"sprite:5", "sprite:4", "sprite:6", "sprite:3", "debug:2",
                                                "view:screen", "rect:1", "text:ui"};
        CHECK(drawn.calls == expected);
    }

    TEST_CASE("world sprites outside the camera view plus one tile are culled and counted")
    {
        const auto repository = emptyRepository();
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        const auto sheet = writeTileSheet();
        // Tile size 16: the margin is 16 world pixels.
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources,
                                  repository, sheet, 16);
        auto sprite = [&](float x, float y) { return ResolvedSprite{sheet.generic_string(), IntRect{{0, 0}, {8, 8}}, 16, 1.f, x, y}; };

        // No camera yet: nothing is culled.
        renderSystem.beginFrame();
        renderSystem.submit(RenderLayer::Characters, 0.f, sprite(5000.f, 5000.f), RenderAnchor::TopLeft);
        renderSystem.endFrame();
        CHECK(drawn.sprites.size() == 1);
        CHECK(renderSystem.lastFrameStats().culled == 0);

        // View: x and y in [0, 100). Visible with margin: [-16, 116).
        drawn = Drawn{};
        renderSystem.SetCameraView(CameraView{50.f, 50.f, 100.f, 100.f});
        renderSystem.beginFrame();
        renderSystem.submit(RenderLayer::Characters, 0.f, sprite(10.f, 10.f), RenderAnchor::TopLeft);    // inside
        renderSystem.submit(RenderLayer::Characters, 0.f, sprite(110.f, 10.f), RenderAnchor::TopLeft);   // in the margin
        renderSystem.submit(RenderLayer::Characters, 0.f, sprite(-23.f, 10.f), RenderAnchor::TopLeft);   // [-23,-15): overlaps the margin by 1
        renderSystem.submit(RenderLayer::Characters, 0.f, sprite(116.f, 10.f), RenderAnchor::TopLeft);   // just past it
        renderSystem.submit(RenderLayer::Characters, 0.f, sprite(50.f, -16.f), RenderAnchor::CenterBottom); // bottom edge on the margin
        renderSystem.submitRect(RenderLayer::UI, 0.f, 5000.f, 5000.f, 1.f, 1.f, Color::Red, true);      // screen space: never culled
        renderSystem.endFrame();

        CHECK(drawn.sprites.size() == 3);
        CHECK(drawn.rectColors.size() == 1);
        CHECK(renderSystem.lastFrameStats().submitted == 6);
        CHECK(renderSystem.lastFrameStats().culled == 2);
    }
}
