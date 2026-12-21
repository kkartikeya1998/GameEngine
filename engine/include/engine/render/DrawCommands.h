#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <type_traits>

#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "engine/render/Color.h"
#include "engine/resources/ResourceHandles.h"

namespace engine
{
enum class RenderAnchor
{
    TopLeft,
    CenterBottom
};

// Which pass a draw belongs to: the first field of its sort key (D36).
// World draws use the camera view, then the debug overlay (same view), then
// screen-space draws use the default view.
enum class DrawPass : std::uint8_t
{
    World = 0,
    Debug = 1,
    Screen = 2
};

// One sprite as the backend draws it. Plain data (D36): RenderSystem builds it
// from a ResolvedSprite at submit, with the texture already a cache handle.
struct SpriteDraw
{
    TextureHandle texture;
    IntRect textureRect;
    Vec2f position;     // world pixels; meaning depends on anchor
    float scale = 1.f;
    RenderAnchor anchor = RenderAnchor::TopLeft;
    // 0..1: how far each texel's colour is mixed towards flashColor, alpha kept
    // (D67). The backend draws a sprite with flash > 0 with its flash shader.
    float flash = 0.f;
    // The sprite is stretched to `stretchX` times its width, turned by `rotation`
    // degrees (clockwise on the screen) and mirrored left to right, in this order
    // and each around `pivot`, a world point.
    float rotation = 0.f;
    bool mirrored = false;
    Vec2f pivot{};
    float stretchX = 1.f;
    Color flashColor = Color::White; // its alpha is not used

    // The world rectangle of the sprite before it is stretched, turned and
    // mirrored: the backend places it there and applies those itself.
    FloatRect placement() const
    {
        const Vec2f size{static_cast<float>(textureRect.size.x) * scale,
                         static_cast<float>(textureRect.size.y) * scale};
        const Vec2f topLeft = anchor == RenderAnchor::TopLeft
                                  ? position
                                  : Vec2f{position.x - size.x * 0.5f, position.y - size.y};
        return FloatRect{topLeft, size};
    }

    // Where a world point of the placement ends up, stretched, turned and mirrored.
    Vec2f turned(Vec2f point) const
    {
        const float angle = rotation * std::numbers::pi_v<float> / 180.f;
        const Vec2f d{(point.x - pivot.x) * stretchX, point.y - pivot.y};
        const float x = d.x * std::cos(angle) - d.y * std::sin(angle);
        const float y = d.x * std::sin(angle) + d.y * std::cos(angle);
        return pivot + Vec2f{mirrored ? -x : x, y};
    }

    // The world rectangle the sprite covers: around its corners when it is turned.
    FloatRect bounds() const
    {
        const FloatRect rect = placement();
        if (rotation == 0.f && !mirrored && stretchX == 1.f)
            return rect;
        const Vec2f a = turned(rect.position);
        const Vec2f b = turned({rect.position.x + rect.size.x, rect.position.y});
        const Vec2f c = turned({rect.position.x, rect.position.y + rect.size.y});
        const Vec2f d = turned(rect.position + rect.size);
        const Vec2f low{std::min({a.x, b.x, c.x, d.x}), std::min({a.y, b.y, c.y, d.y})};
        const Vec2f high{std::max({a.x, b.x, c.x, d.x}), std::max({a.y, b.y, c.y, d.y})};
        return FloatRect{low, high - low};
    }
};

static_assert(std::is_trivially_copyable_v<SpriteDraw>);

// A flat-coloured ring as the backend draws it: everything between two circles
// around one centre. With innerRadius 0 it is a disc. Radii are >= 0, the
// inner one below the outer one (RenderSystem::submitRing sees to it).
struct RingDraw
{
    Vec2f center;
    float innerRadius = 0.f;
    float outerRadius = 0.f;
    Color color;
};

static_assert(std::is_trivially_copyable_v<RingDraw>);

} // namespace engine
