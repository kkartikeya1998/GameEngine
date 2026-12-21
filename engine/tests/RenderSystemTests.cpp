// Tests for RenderSystem (engine/render/RenderSystem.h): viewportSize (S05:
// UI lays out against it instead of compile-time constants), tiles given as a
// texture and a rectangle (A05), and draw data reaching the backend as engine
// types with resolved handles (S24), and a sprite's flash passed through
// (exp_evo E07).
// Also a sprite turned and mirrored around a pivot (move_effects).
// Uses a fake IRenderer and a 1x1 image written to the temp directory.
#include <doctest/doctest.h>

#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <vector>

#include <SFML/Graphics/Image.hpp>

#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/render/IRenderer.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"

namespace engine
{
namespace
{
    // What the fake backend was asked to draw.
    struct Drawn
    {
        std::vector<SpriteDraw> sprites;
        std::vector<ResolvedText> texts;
        std::vector<Color> rectColors;
        std::vector<RingDraw> rings;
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
        void drawRing(const RingDraw &ring) override
        {
            if (drawn_)
            {
                drawn_->rings.push_back(ring);
                drawn_->calls.push_back(std::format("ring:{}", ring.center.x));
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

    std::filesystem::path writeImage()
    {
        auto path = std::filesystem::temp_directory_path() / "engine_tests_render_image.png";
        sf::Image image(sf::Vector2u{1, 1}, sf::Color::White);
        REQUIRE(image.saveToFile(path));
        return path;
    }
}

TEST_SUITE("RenderSystem")
{
    TEST_CASE("viewportSize reports the renderer's screen-space size")
    {
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{1024.f, 576.f}), resources, 16);

        CHECK(renderSystem.viewportSize() == Vec2f{1024.f, 576.f});
    }

    TEST_CASE("submitTile draws the given rectangle of the given texture at its grid cell")
    {
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources, 16);
        const TextureHandle texture = resources.texture(writeImage().generic_string());

        renderSystem.beginFrame();
        renderSystem.submitTile(3, 2, TileDrawInfo{texture, IntRect{{8, 4}, {32, 32}}, 0.5f, RenderLayer::Terrain, 1.f});
        renderSystem.submitTile(0, 0, TileDrawInfo{texture, IntRect{{0, 0}, {32, 32}}, 0.5f}); // z 0: drawn first
        renderSystem.endFrame();

        REQUIRE(drawn.sprites.size() == 2);
        CHECK(drawn.sprites[0].position == Vec2f{0.f, 0.f});
        CHECK(drawn.sprites[1].position == Vec2f{48.f, 32.f});
        CHECK(drawn.sprites[1].texture == texture);
        CHECK(drawn.sprites[1].textureRect == IntRect{{8, 4}, {32, 32}});
        CHECK(drawn.sprites[1].scale == 0.5f);
        CHECK(drawn.sprites[1].anchor == RenderAnchor::TopLeft);
    }

    TEST_CASE("a sprite submitted with a texture path reaches the backend with the cache's handle")
    {
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        const auto image = writeImage();
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources, 16);

        ResolvedSprite sprite{image.generic_string(), IntRect{{0, 0}, {1, 1}}, 16, 1.f, 3.f, 4.f};
        renderSystem.beginFrame();
        renderSystem.submit(RenderLayer::Characters, 0.f, sprite, RenderAnchor::TopLeft);
        renderSystem.endFrame();

        REQUIRE(drawn.sprites.size() == 1);
        CHECK(drawn.sprites[0].texture == resources.texture(image.generic_string()));
        CHECK(drawn.sprites[0].textureRect == IntRect{{0, 0}, {1, 1}});
        CHECK(resources.fileLoads() == 1); // looked up twice, read once
    }

    TEST_CASE("a sprite's flash reaches the backend with its colour, 0 and white by default and clamped to 0..1")
    {
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        const auto image = writeImage();
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources, 16);

        auto sprite = [&](float x, float flash)
        {
            ResolvedSprite resolved{image.generic_string(), IntRect{{0, 0}, {1, 1}}, 16, 1.f, x, 0.f};
            resolved.flash = flash;
            resolved.flashColor = Color::Red;
            return resolved;
        };
        renderSystem.beginFrame();
        renderSystem.submit(RenderLayer::Characters, 0.f,
                            ResolvedSprite{image.generic_string(), IntRect{{0, 0}, {1, 1}}, 16, 1.f, 0.f, 0.f},
                            RenderAnchor::TopLeft); // flash left out
        renderSystem.submit(RenderLayer::Characters, 1.f, sprite(1.f, 0.25f), RenderAnchor::TopLeft);
        renderSystem.submit(RenderLayer::Characters, 2.f, sprite(2.f, 3.f), RenderAnchor::TopLeft);
        renderSystem.submit(RenderLayer::Characters, 3.f, sprite(3.f, -1.f), RenderAnchor::TopLeft);
        renderSystem.endFrame();

        REQUIRE(drawn.sprites.size() == 4); // in z order
        CHECK(drawn.sprites[0].flash == 0.f);
        CHECK(drawn.sprites[0].flashColor == Color::White);
        CHECK(drawn.sprites[1].flash == 0.25f);
        CHECK(drawn.sprites[1].flashColor == Color::Red);
        CHECK(drawn.sprites[2].flash == 1.f);
        CHECK(drawn.sprites[3].flash == 0.f);
    }

    TEST_CASE("a turned sprite covers its turned corners, mirrored after the turn")
    {
        // 20 x 10, its bottom centre 4 below the pivot.
        SpriteDraw draw{TextureHandle{}, IntRect{{0, 0}, {20, 10}}, {100.f, 104.f}, 1.f, RenderAnchor::CenterBottom};
        draw.pivot = {100.f, 100.f};
        CHECK(draw.bounds() == FloatRect{{90.f, 94.f}, {20.f, 10.f}});

        const auto same = [](Vec2f a, Vec2f b)
        {
            CHECK(a.x == doctest::Approx(b.x));
            CHECK(a.y == doctest::Approx(b.y));
        };
        draw.rotation = 90.f; // clockwise: right goes down, down goes left
        same(draw.turned({110.f, 100.f}), {100.f, 110.f});
        same(draw.bounds().position, {96.f, 90.f});
        same(draw.bounds().size, {10.f, 20.f});

        draw.mirrored = true;
        same(draw.turned({110.f, 100.f}), {100.f, 110.f});
        same(draw.bounds().position, {94.f, 90.f});
        same(draw.placement().position, {90.f, 94.f}); // unchanged
    }

    TEST_CASE("a sprite is stretched along its own width around the pivot, before it is turned and mirrored")
    {
        // 20 x 10, from 15 left to 5 right of the pivot and all above it.
        SpriteDraw draw{TextureHandle{}, IntRect{{0, 0}, {20, 10}}, {95.f, 100.f}, 1.f, RenderAnchor::CenterBottom};
        draw.pivot = {100.f, 100.f};
        CHECK(draw.stretchX == 1.f);

        const auto same = [](Vec2f a, Vec2f b)
        {
            CHECK(a.x == doctest::Approx(b.x));
            CHECK(a.y == doctest::Approx(b.y));
        };
        draw.stretchX = 0.6f;
        same(draw.turned({85.f, 90.f}), {91.f, 90.f}); // its height is kept
        same(draw.bounds().position, {91.f, 90.f});
        same(draw.bounds().size, {12.f, 10.f});

        draw.mirrored = true;
        same(draw.bounds().position, {97.f, 90.f});
        same(draw.bounds().size, {12.f, 10.f});

        draw.mirrored = false;
        draw.rotation = 90.f; // its width now runs down
        same(draw.bounds().position, {100.f, 91.f});
        same(draw.bounds().size, {10.f, 12.f});
    }

    TEST_CASE("a sprite's turn reaches the backend, and it is culled by where it ends up")
    {
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources, 1);

        // x 50 to 150, outside the view (-120 to -80) until it is mirrored at 0.
        ResolvedSprite sprite{writeImage().generic_string(), IntRect{{0, 0}, {100, 1}}, 1, 1.f, 50.f, 0.f};
        renderSystem.beginFrame();
        renderSystem.setCameraView(CameraView{-100.f, 0.f, 40.f, 40.f});
        renderSystem.submit(RenderLayer::Characters, 0.f, sprite, RenderAnchor::TopLeft);
        sprite.rotation = 10.f;
        sprite.mirrored = true;
        sprite.stretchX = 0.9f;
        renderSystem.submit(RenderLayer::Characters, 0.f, sprite, RenderAnchor::TopLeft);
        renderSystem.endFrame();

        CHECK(renderSystem.lastFrameStats().culled == 1);
        REQUIRE(drawn.sprites.size() == 1);
        CHECK(drawn.sprites[0].rotation == 10.f);
        CHECK(drawn.sprites[0].mirrored);
        CHECK(drawn.sprites[0].stretchX == 0.9f);
        CHECK(drawn.sprites[0].pivot == Vec2f{0.f, 0.f});
    }

    TEST_CASE("rings reach the backend in the order of their layer and z, in the pass they were submitted to")
    {
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources, 16);

        renderSystem.beginFrame();
        renderSystem.submitRing(RenderLayer::UI, 0.f, {4.f, 0.f}, 1.f, 2.f, Color::Red, true);
        renderSystem.submitRing(RenderLayer::Characters, 1.f, {3.f, 5.f}, 10.f, 12.f, Color::Yellow);
        renderSystem.submitRect(RenderLayer::Characters, 0.f, 2.f, 0.f, 1.f, 1.f, Color::Red);
        renderSystem.submitRing(RenderLayer::Characters, -1.f, {1.f, 0.f}, 0.f, 8.f, Color::Blue);
        renderSystem.endFrame();

        CHECK(drawn.calls == std::vector<std::string>{"ring:1", "rect:2", "ring:3", "view:screen", "ring:4"});
        REQUIRE(drawn.rings.size() == 3);
        CHECK(drawn.rings[1].center == Vec2f{3.f, 5.f});
        CHECK(drawn.rings[1].innerRadius == 10.f);
        CHECK(drawn.rings[1].outerRadius == 12.f);
        CHECK(drawn.rings[1].color == Color::Yellow);
        CHECK(renderSystem.lastFrameStats().submitted == 4);
    }

    TEST_CASE("a ring without an area isn't queued, and a negative inner radius gives a disc")
    {
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources, 16);

        renderSystem.beginFrame();
        renderSystem.submitRing(RenderLayer::UI, 0.f, {0.f, 0.f}, 5.f, 5.f, Color::Red);
        renderSystem.submitRing(RenderLayer::UI, 0.f, {0.f, 0.f}, 5.f, 0.f, Color::Red);
        renderSystem.submitRing(RenderLayer::UI, 0.f, {0.f, 0.f}, -3.f, 0.f, Color::Red);
        renderSystem.submitRing(RenderLayer::UI, 0.f, {0.f, 0.f}, -3.f, 4.f, Color::Red);
        renderSystem.endFrame();

        REQUIRE(drawn.rings.size() == 1);
        CHECK(drawn.rings[0].innerRadius == 0.f);
        CHECK(drawn.rings[0].outerRadius == 4.f);
        CHECK(renderSystem.lastFrameStats().submitted == 1);
    }

    TEST_CASE("text and rects are stored as data and drawn with their font handle and colour")
    {
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources, 16);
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
        CHECK(drawn.texts[0].outline == TextOutline{}); // none unless asked for
        CHECK(drawn.texts[0].stretchX == 1.f);
        REQUIRE(drawn.rectColors.size() == 1);
        CHECK(drawn.rectColors[0] == Color(1, 2, 3, 4));
    }

    TEST_CASE("a text's outline and stretch reach the backend, and leave the text where it is")
    {
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources, 16);
        const FontHandle font = resources.font("no_such_font.ttf");

        renderSystem.beginFrame();
        renderSystem.submitText(RenderLayer::UI, 0.f, font, "-12", 5.f, 6.f, 20u, Color::White, false,
                                TextOutline{2.f, Color(1, 2, 3, 4)}, 1.5f);
        renderSystem.endFrame();

        REQUIRE(drawn.texts.size() == 1);
        CHECK(drawn.texts[0].outline == TextOutline{2.f, Color(1, 2, 3, 4)});
        CHECK(drawn.texts[0].stretchX == 1.5f);
        CHECK(drawn.texts[0].position == Vec2f{5.f, 6.f});
    }

    TEST_CASE("draws reach the backend sorted: world by layer and z, then debug, then screen")
    {
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        const auto image = writeImage();
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources, 16);
        const FontHandle font = resources.font("no_such_font.ttf");
        auto sprite = [&](float x) { return ResolvedSprite{image.generic_string(), IntRect{{0, 0}, {1, 1}}, 16, 1.f, x, 0.f}; };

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
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        const auto image = writeImage();
        // Tile size 16: the margin is 16 world pixels.
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources, 16);
        auto sprite = [&](float x, float y) { return ResolvedSprite{image.generic_string(), IntRect{{0, 0}, {8, 8}}, 16, 1.f, x, y}; };

        // No camera yet: nothing is culled.
        renderSystem.beginFrame();
        renderSystem.submit(RenderLayer::Characters, 0.f, sprite(5000.f, 5000.f), RenderAnchor::TopLeft);
        renderSystem.endFrame();
        CHECK(drawn.sprites.size() == 1);
        CHECK(renderSystem.lastFrameStats().culled == 0);

        // View: x and y in [0, 100). Visible with margin: [-16, 116).
        drawn = Drawn{};
        renderSystem.setCameraView(CameraView{50.f, 50.f, 100.f, 100.f});
        CHECK(renderSystem.cameraView().centerX == 50.f);
        CHECK(renderSystem.cameraView().viewHeight == 100.f);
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

    TEST_CASE("a screen sprite is drawn after the world in the screen's view, in its layer, and never culled")
    {
        FileSystemAssetResolver resolver("");
        ResourceCache resources(resolver);
        Drawn drawn;
        const auto image = writeImage();
        RenderSystem renderSystem(std::make_unique<FixedViewportRenderer>(Vec2f{16.f, 16.f}, &drawn), resources, 16);
        auto sprite = [&](float x) { return ResolvedSprite{image.generic_string(), IntRect{{0, 0}, {8, 8}}, 16, 1.f, x, 0.f}; };

        renderSystem.setCameraView(CameraView{50.f, 50.f, 100.f, 100.f});
        renderSystem.beginFrame();
        renderSystem.submit(RenderLayer::UI, 1.f, sprite(5000.f), RenderAnchor::TopLeft, /*screenSpace=*/true);
        renderSystem.submitRect(RenderLayer::UI, 0.f, 0.f, 0.f, 1.f, 1.f, Color::Red, true);
        renderSystem.submit(RenderLayer::UI, 9.f, sprite(10.f), RenderAnchor::TopLeft);
        renderSystem.endFrame();

        REQUIRE(drawn.sprites.size() == 2);
        CHECK(drawn.sprites[0].position.x == 10.f);
        CHECK(drawn.sprites[1].position.x == 5000.f);
        REQUIRE(drawn.calls.size() == 4); // the world's sprite, the view, the rect below, the screen's sprite
        CHECK(drawn.calls[1] == "view:screen");
        CHECK(renderSystem.lastFrameStats().culled == 0);
    }
}

} // namespace engine
