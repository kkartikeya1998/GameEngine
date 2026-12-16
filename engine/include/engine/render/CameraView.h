#pragma once

#include "engine/math/Vec2.h"

namespace engine
{
// ---------------------------------------------------------------------------
// CameraView — pure rendering data: world-space center point plus viewport
// size in pixels. Engine-owned, carries no gameplay semantics (no follow
// target, no zoom, no active flag). This is the only "camera" type
// RenderSystem is allowed to know about.
// ---------------------------------------------------------------------------
struct CameraView {
    float centerX = 0.f;
    float centerY = 0.f;
    float viewWidth = 0.f;
    float viewHeight = 0.f;
};

// The world point drawn at `pixel` (window pixels, top-left origin) when the
// world pass uses `view` in a window of `windowSize` pixels. It matches
// SFMLRenderer::beginWorldView: the view covers the whole window and is
// stretched when the window is resized, with no letterbox. A window with a
// zero side has no pixels to map; the view's centre is returned.
inline Vec2f windowToWorld(Vec2f pixel, Vec2u windowSize, const CameraView &view)
{
    if (windowSize.x == 0 || windowSize.y == 0)
        return Vec2f{view.centerX, view.centerY};
    const float u = pixel.x / static_cast<float>(windowSize.x); // 0 at the left edge, 1 at the right
    const float v = pixel.y / static_cast<float>(windowSize.y);
    return Vec2f{view.centerX + (u - 0.5f) * view.viewWidth,
                 view.centerY + (v - 0.5f) * view.viewHeight};
}

} // namespace engine
