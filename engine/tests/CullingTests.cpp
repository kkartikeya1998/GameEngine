// Culling: view rectangle and visible tile range (S26, D36).

#include <doctest/doctest.h>

#include "engine/render/Culling.h"

namespace engine
{
TEST_CASE("Culling: the view rect is centred on the camera")
{
    const FloatRect view = Culling::viewRect(CameraView{100.f, 50.f, 40.f, 20.f});
    CHECK(view == FloatRect{Vec2f{80.f, 40.f}, Vec2f{40.f, 20.f}});
    CHECK(Culling::hasView(CameraView{0.f, 0.f, 40.f, 20.f}));
    CHECK_FALSE(Culling::hasView(CameraView{}));
}

TEST_CASE("Culling: a 33x26 map submits roughly the visible tiles only")
{
    // The game's camera: 1024x576 world pixels (8 x 4.5 tiles of 128), centred on the map.
    const float tile = 128.f;
    const CameraView camera{33 * tile / 2.f, 26 * tile / 2.f, 1024.f, 576.f};

    const Culling::TileRange range = Culling::visibleTiles(camera, tile, 33, 26);
    // x: 1600..2624 → tiles 12..20, ± 1; y: 1376..1952 → tiles 10..15, ± 1.
    CHECK(range == Culling::TileRange{11, 9, 22, 17});
    CHECK(range.count() == 88); // of 858
}

TEST_CASE("Culling: the tile range is clamped to the grid")
{
    const float tile = 10.f;
    // Camera at the top-left corner: the range starts at 0, not -1.
    const Culling::TileRange corner = Culling::visibleTiles(CameraView{0.f, 0.f, 40.f, 20.f}, tile, 100, 100);
    CHECK(corner == Culling::TileRange{0, 0, 3, 2});

    // A view larger than the map covers the whole map.
    CHECK(Culling::visibleTiles(CameraView{50.f, 50.f, 1000.f, 1000.f}, tile, 11, 7) ==
          Culling::TileRange{0, 0, 11, 7});

    // A view entirely off the map covers nothing.
    CHECK(Culling::visibleTiles(CameraView{-500.f, -500.f, 40.f, 20.f}, tile, 11, 7).count() == 0);

    // No camera: the whole grid.
    CHECK(Culling::visibleTiles(CameraView{}, tile, 11, 7) == Culling::TileRange{0, 0, 11, 7});
}

} // namespace engine
