#include "engine/render/Culling.h"

#include <algorithm>
#include <cmath>

namespace engine
{
bool Culling::hasView(const CameraView &camera)
{
    return camera.viewWidth > 0.f && camera.viewHeight > 0.f;
}

FloatRect Culling::viewRect(const CameraView &camera)
{
    return FloatRect{Vec2f{camera.centerX - camera.viewWidth * 0.5f, camera.centerY - camera.viewHeight * 0.5f},
                     Vec2f{camera.viewWidth, camera.viewHeight}};
}

Culling::TileRange Culling::visibleTiles(const CameraView &camera, float tileSize, int width, int height, int marginTiles)
{
    const TileRange all{0, 0, std::max(width, 0), std::max(height, 0)};
    if (!hasView(camera) || tileSize <= 0.f)
        return all;

    const FloatRect view = viewRect(camera);
    const int x0 = static_cast<int>(std::floor(view.position.x / tileSize)) - marginTiles;
    const int y0 = static_cast<int>(std::floor(view.position.y / tileSize)) - marginTiles;
    const int x1 = static_cast<int>(std::ceil((view.position.x + view.size.x) / tileSize)) + marginTiles;
    const int y1 = static_cast<int>(std::ceil((view.position.y + view.size.y) / tileSize)) + marginTiles;

    TileRange range{std::clamp(x0, 0, all.x1), std::clamp(y0, 0, all.y1),
                    std::clamp(x1, 0, all.x1), std::clamp(y1, 0, all.y1)};
    if (range.x1 < range.x0)
        range.x1 = range.x0;
    if (range.y1 < range.y0)
        range.y1 = range.y0;
    return range;
}

} // namespace engine
