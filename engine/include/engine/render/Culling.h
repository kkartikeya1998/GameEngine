#pragma once

#include "engine/math/Rect.h"
#include "engine/render/CameraView.h"

namespace engine
{
// ---------------------------------------------------------------------------
// Culling helpers (D36). A CameraView with a non-positive size means "no
// camera yet": nothing is culled.
// ---------------------------------------------------------------------------
namespace Culling
{
    // Half-open grid range [x0, x1) x [y0, y1).
    struct TileRange
    {
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;

        int count() const { return (x1 - x0) * (y1 - y0); }
        friend bool operator==(const TileRange &, const TileRange &) = default;
    };

    bool hasView(const CameraView &camera);

    // The world rectangle the camera shows.
    FloatRect viewRect(const CameraView &camera);

    // The tiles of a width x height grid (tileSize world pixels each) that
    // overlap the view, grown by marginTiles on each side and clamped to the
    // grid. The whole grid if the camera has no view.
    TileRange visibleTiles(const CameraView &camera, float tileSize, int width, int height, int marginTiles = 1);
}

} // namespace engine
