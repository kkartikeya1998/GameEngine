// Tests for MapRenderer (pokemon_rpg/state/MapRenderer.h): a map whose two layers
// use two images, drawn through a RenderSystem with a fake backend.
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

#include <SFML/Graphics/Image.hpp>

#include "TempFolder.h"
#include "TestAssets.h"
#include "engine/render/IRenderer.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/state/MapRenderer.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::CameraView;
using engine::Color;
using engine::EngineConfig;
using engine::IntRect;
using engine::IRenderer;
using engine::JsonMetadataSource;
using engine::RenderSystem;
using engine::ResolvedText;
using engine::ResourceCache;
using engine::SpriteDraw;
using engine::TempFolder;
using engine::TextureHandle;
using engine::Vec2f;
using engine::WindowEvent;
namespace Culling = engine::Culling;

namespace
{
    // Records the sprites it is asked to draw.
    class SpriteRecorder : public IRenderer
    {
    public:
        explicit SpriteRecorder(std::vector<SpriteDraw> &sprites) : sprites_(sprites) {}

        void clear() override {}
        void beginWorldView(const CameraView &) override {}
        void setDefaultView() override {}
        void drawSprite(const SpriteDraw &sprite) override { sprites_.push_back(sprite); }
        void drawDebugRect(float, float, float, float) override {}
        void drawRect(float, float, float, float, Color, bool) override {}
        void drawRing(const engine::RingDraw &) override {}
        void drawText(const ResolvedText &) override {}
        Vec2f viewportSize() const override { return {64.f, 64.f}; }
        void present() override {}
        bool isOpen() const override { return true; }
        std::optional<WindowEvent> pollEvent() override { return std::nullopt; }

    private:
        std::vector<SpriteDraw> &sprites_; // the fixture's, declared before the RenderSystem
    };

    // A 3x1 map of 32 px tiles: "grass" (16 px per tile) everywhere, and
    // "cave" (64 px per tile) on top in the last two cells.
    struct Fixture
    {
        explicit Fixture(const std::string &name) : root("map_renderer_" + name), assets(config()), map(3, 1, 32.f)
        {
            for (const char *image : {"grass.png", "cave.png"})
                REQUIRE(sf::Image(sf::Vector2u{1, 1}, sf::Color::White).saveToFile(root.path() / image));
            root.write("tilesets/grass.tileset.json", R"({"image": "assets://grass.png", "pixelsPerTile": 16,
                                                          "columns": 2, "count": 2, "tiles": {}})");
            root.write("tilesets/cave.tileset.json", R"({"image": "assets://cave.png", "pixelsPerTile": 64,
                                                         "columns": 1, "count": 2, "tiles": {"1": {"terrain": "wall"}}})");
            GameAssets::registerSections(assets);
            assets.loadFolder(root.path(), JsonMetadataSource{});
            assets.finalize();
            REQUIRE(map.addLayer(TileLayer{"ground", *assets.find<Tileset>("grass"), {0, 1, 0}}).ok());
            REQUIRE(map.addLayer(TileLayer{"rocks", *assets.find<Tileset>("cave"), {-1, 0, 1}}).ok());
        }

        EngineConfig config() const
        {
            EngineConfig config;
            config.tileSize = 32;
            config.assetRoot = root.path();
            return config;
        }

        void draw(const Culling::TileRange &range)
        {
            renderSystem.beginFrame();
            MapRenderer::submitTiles(renderSystem, resources, map, range);
            renderSystem.endFrame();
        }

        TempFolder root;
        AssetDatabase assets;
        Map map;
        std::vector<SpriteDraw> sprites;
        ResourceCache resources{assets.resolver()};
        RenderSystem renderSystem{std::make_unique<SpriteRecorder>(sprites), resources, 32};
    };
}

TEST_SUITE("MapRenderer")
{
    TEST_CASE("a map draws from two images, the second layer over the first")
    {
        Fixture f("two_images");
        f.draw({0, 0, 3, 1});

        const TextureHandle grass = f.resources.texture("assets://grass.png");
        const TextureHandle cave = f.resources.texture("assets://cave.png");
        REQUIRE(grass != cave);
        CHECK_FALSE(f.resources.isPlaceholder(grass));
        CHECK_FALSE(f.resources.isPlaceholder(cave));

        REQUIRE(f.sprites.size() == 5); // the empty cell of "rocks" isn't drawn
        for (int i = 0; i < 3; ++i)
        {
            CHECK(f.sprites[i].texture == grass);
            CHECK(f.sprites[i].scale == 2.f);
            CHECK(f.sprites[i].position == Vec2f{i * 32.f, 0.f});
        }
        CHECK(f.sprites[1].textureRect == IntRect{{16, 0}, {16, 16}});
        for (int i = 3; i < 5; ++i)
        {
            CHECK(f.sprites[i].texture == cave);
            CHECK(f.sprites[i].scale == 0.5f);
        }
        CHECK(f.sprites[4].textureRect == IntRect{{0, 64}, {64, 64}});
        CHECK(f.sprites[4].position == Vec2f{64.f, 0.f});
        CHECK(f.map.tile_at(2, 0).getTerrain() == TerrainType::Wall); // and its terrain counts
    }

    TEST_CASE("only the tiles in the range are drawn")
    {
        Fixture f("range");
        f.draw({1, 0, 2, 1});
        REQUIRE(f.sprites.size() == 2); // one per layer
        CHECK(f.sprites[0].position == Vec2f{32.f, 0.f});
        CHECK(f.sprites[1].position == Vec2f{32.f, 0.f});
    }
}

} // namespace pokemon_rpg
