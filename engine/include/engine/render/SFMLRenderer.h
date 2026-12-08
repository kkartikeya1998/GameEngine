#pragma once

#include <memory>
#include <SFML/Graphics/Color.hpp>

#include "engine/core/EngineConfig.h"
#include "engine/render/IRenderer.h"
#include "engine/render/ResolvedSprite.h"


namespace sf { class RenderWindow; }
class ResourceCache;

class SFMLRenderer : public IRenderer
{
public:
    // resources must outlive the renderer (Application declares it first).
    SFMLRenderer(const EngineConfig &config, ResourceCache &resources);
    ~SFMLRenderer() override;

    void clear() override;
    void beginWorldView(const CameraView &camera) override;
    void setDefaultView() override;
    void drawEntity(const ResolvedSprite &sprite, RenderAnchor anchor) override;
    void drawDebugRect(float x, float y, float width, float height) override;
    void drawRect(float x, float y, float width, float height, sf::Color color, bool screenSpace) override;
    void drawText(const sf::Text& text) override;
    sf::Vector2f viewportSize() const override;
    void present() override;
    bool isOpen() const override;
    std::optional<sf::Event> pollEvent() override;

private:
    std::unique_ptr<sf::RenderWindow> window_;
    // Owned by Application, declared before the RenderSystem that owns this
    // renderer. Loads each texture once; a missing one is a placeholder.
    ResourceCache &resources_;
};