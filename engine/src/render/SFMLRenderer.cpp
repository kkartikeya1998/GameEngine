#include "render/SFMLRenderer.h"
#include "engine/utility/EngineExceptions.h"
#include "engine/logging/Logger.h"
#include "engine/resources/ResourceCache.h"
#include "resources/ResourceStorage.h"
#include "input/SfmlInput.h"
#include <SFML/Graphics.hpp>
#include <format>

namespace
{
    // Engine value types → SFML, at the draw call (D34).
    sf::Color toSf(Color c) { return sf::Color(c.r, c.g, c.b, c.a); }
    sf::IntRect toSf(const IntRect &r) { return sf::IntRect{{r.position.x, r.position.y}, {r.size.x, r.size.y}}; }
}

SFMLRenderer::SFMLRenderer(const EngineConfig &config, ResourceCache &resources)
    : resources_(resources)
{
    const unsigned int width = config.windowWidth;
    const unsigned int height = config.windowHeight;

    LOG_INFO("Initializing renderer");
    window_ = std::make_unique<sf::RenderWindow>(
        sf::VideoMode(sf::Vector2u(width, height), 32),
        config.windowTitle);
    LOG_INFO(std::format("Created SFML window: {}x{}", width, height));
    if (!window_->isOpen())
    {
        // Unrecoverable: no display, driver failure, headless environment,
        // etc. — there's nothing sensible to render into. Thrown with full
        // context in the message and NOT logged here too; this propagates
        // through Game's constructor to main()'s single top-level
        // boundary, which logs it once (see main.cpp) rather than twice.
        throw RendererInitException(
            std::format("SFMLRenderer: failed to create window ({}x{})", width, height));
    }

    window_->setFramerateLimit(config.frameRateLimit);
    // One KeyPressed per physical press: InputManager wants edges, not OS repeats.
    window_->setKeyRepeatEnabled(false);
    LOG_INFO(std::format("SFML Renderer initialized: {}x{}", width, height));
}

SFMLRenderer::~SFMLRenderer() = default;

void SFMLRenderer::clear()
{
    LOG_TRACE("Clearing window");
    window_->clear(sf::Color::Black);
}

void SFMLRenderer::beginWorldView(const CameraView &camera)
{
    LOG_TRACE("Setting world view");
    window_->setView(sf::View(
        sf::Vector2f(camera.centerX, camera.centerY),
        sf::Vector2f(camera.viewWidth, camera.viewHeight)));
}

void SFMLRenderer::present()
{
    LOG_TRACE("Presenting window");
    window_->display();
}

bool SFMLRenderer::isOpen() const
{
    return window_ && window_->isOpen();
}

void SFMLRenderer::drawEntity(const ResolvedSprite &sprite, RenderAnchor anchor)
{
    // RenderSystem::submit has resolved any texturePath to a handle.
    sf::Sprite sfSprite(resources_.storage().texture(sprite.texture));
    sfSprite.setTextureRect(toSf(sprite.textureRect));

    const float scale = sprite.renderScale;
    sfSprite.setScale(sf::Vector2f(scale, scale));

    const float width = sprite.textureRect.size.x * scale;
    const float height = sprite.textureRect.size.y * scale;

    sf::Vector2f pos = (anchor == RenderAnchor::TopLeft)
                           ? sf::Vector2f(sprite.x, sprite.y)
                           : sf::Vector2f(sprite.x - width * 0.5f, sprite.y - height);

    sfSprite.setPosition(pos);
    window_->draw(sfSprite);
}

void SFMLRenderer::drawDebugRect(float x, float y, float width, float height)
{
    static constexpr float kMargins[] = {0.f, 5.f, 10.f, 20.f};
    static constexpr float kThicknesses[] = {3.f, 2.f, 2.f, 1.f};
    static const sf::Color kColors[] = {
        sf::Color(255, 0, 0),
        sf::Color(255, 80, 80),
        sf::Color(255, 150, 150),
        sf::Color(255, 210, 210),
    };

    for (std::size_t i = 0; i < std::size(kMargins); ++i)
    {
        float margin = kMargins[i];
        sf::RectangleShape rect(sf::Vector2f(width + 2.f * margin, height + 2.f * margin));
        rect.setPosition(sf::Vector2f(x - margin, y - margin));
        rect.setFillColor(sf::Color::Transparent);
        rect.setOutlineColor(kColors[i]);
        rect.setOutlineThickness(kThicknesses[i]);
        window_->draw(rect);
    }
}

void SFMLRenderer::drawRect(float x, float y, float width, float height,
                            Color color, bool /*screenSpace*/)
{
    sf::RectangleShape rect(sf::Vector2f(width, height));
    rect.setPosition(sf::Vector2f(x, y));
    rect.setFillColor(toSf(color));
    window_->draw(rect);
}

void SFMLRenderer::drawText(const ResolvedText &text)
{
    // Built per draw from plain data; the font is owned by the cache.
    sf::Text sfText(resources_.storage().font(text.font), text.text, text.characterSize);
    sfText.setFillColor(toSf(text.color));
    sfText.setPosition(sf::Vector2f{text.position.x, text.position.y});
    window_->draw(sfText);
}

Vec2f SFMLRenderer::viewportSize() const
{
    // The default view keeps the creation size when the window is resized
    // (SFML stretches it), so screen-space coordinates stay stable.
    const sf::Vector2f size = window_->getDefaultView().getSize();
    return Vec2f{size.x, size.y};
}

void SFMLRenderer::setDefaultView()
{
    window_->setView(window_->getDefaultView());
}

std::optional<WindowEvent> SFMLRenderer::pollEvent()
{
    while (const std::optional<sf::Event> event = window_->pollEvent())
    {
        if (auto translated = SfmlInput::toWindowEvent(*event))
            return translated;
    }
    return std::nullopt;
}