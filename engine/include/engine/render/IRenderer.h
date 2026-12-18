#pragma once

#include <optional>
#include <string>
#include "engine/input/WindowEvent.h"
#include "engine/math/Vec2.h"
#include "engine/render/CameraView.h"
#include "engine/render/Color.h"
#include "engine/render/DrawCommands.h"
#include "engine/render/ResolvedText.h"

namespace engine
{
// The backend contract. Speaks only engine types (D34): textures and fonts
// arrive as ResourceCache handles, colours and sizes as engine values.
// RenderSystem calls the draw functions in sorted order (D36).
class IRenderer
{
public:
    virtual ~IRenderer() = default;

    virtual void clear() = 0;
    virtual void beginWorldView(const CameraView &camera) = 0;
    virtual void setDefaultView() = 0;

    // sprite.texture is always valid here (RenderSystem resolves paths).
    virtual void drawSprite(const SpriteDraw &sprite) = 0;

    virtual void drawDebugRect(float x, float y, float width, float height) = 0;
    virtual void drawRect(float x, float y, float width, float height, Color color, bool screenSpace) = 0;
    virtual void drawRing(const RingDraw &ring) = 0;
    virtual void drawText(const ResolvedText &text) = 0;

    // Size of the screen-space coordinate system (the default view) in
    // pixels: what screenSpace draws and UI layouts are measured against.
    virtual Vec2f viewportSize() const = 0;

    virtual void present() = 0;
    virtual bool isOpen() const = 0;
    // The backend owns the window, so it reports the window's events, in
    // engine terms (D35). Only Application pumps them (into InputManager).
    virtual std::optional<WindowEvent> pollEvent() = 0;
};

} // namespace engine
