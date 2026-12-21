#pragma once

#include <memory>

#include "engine/core/EngineConfig.h"
#include "engine/render/IRenderer.h"


namespace sf { class RenderWindow; class Shader; }

namespace engine
{
class ResourceCache;

// ---------------------------------------------------------------------------
// SFMLRenderer — the SFML backend, and with ResourceCache.cpp the only engine
// code that makes SFML graphics calls. Engine-private (engine/src): it
// converts the engine's draw data (SpriteDraw/ResolvedText, Color, Rect)
// to SFML at draw time (D34). A sprite with flash > 0 is drawn with a
// fragment shader built from a string at construction (D67); without shader
// support it is drawn plain, after one WARN.
// ---------------------------------------------------------------------------
class SFMLRenderer : public IRenderer
{
public:
    // resources must outlive the renderer (Application declares it first).
    SFMLRenderer(const EngineConfig &config, ResourceCache &resources);
    ~SFMLRenderer() override;

    void clear() override;
    void beginWorldView(const CameraView &camera) override;
    void setDefaultView() override;
    void drawSprite(const SpriteDraw &sprite) override;
    void drawDebugRect(float x, float y, float width, float height) override;
    void drawRect(float x, float y, float width, float height, Color color, bool screenSpace) override;
    void drawRing(const RingDraw &ring) override;
    void drawText(const ResolvedText &text) override;
    Vec2f viewportSize() const override;
    void present() override;
    bool isOpen() const override;
    std::optional<WindowEvent> pollEvent() override; // skips SFML events the engine doesn't use

private:
    std::unique_ptr<sf::RenderWindow> window_;
    // Owned by Application, declared before the RenderSystem that owns this
    // renderer. Loads each texture once; a missing one is a placeholder.
    ResourceCache &resources_;
    // Mixes each texel towards "flashColor" by the "flash" uniform, alpha kept. Null
    // if the machine has no shaders or the shader didn't compile.
    std::unique_ptr<sf::Shader> flashShader_;
};

} // namespace engine
