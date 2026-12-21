#include "render/SFMLRenderer.h"
#include "engine/utility/EngineExceptions.h"
#include "engine/logging/Logger.h"
#include "engine/resources/ResourceCache.h"
#include "resources/ResourceStorage.h"
#include "input/SfmlInput.h"
#include <SFML/Graphics.hpp>
#include <cmath>
#include <cstddef>
#include <format>
#include <numbers>

namespace engine
{
namespace
{
    // Engine value types → SFML, at the draw call (D34).
    sf::Color toSf(Color c) { return sf::Color(c.r, c.g, c.b, c.a); }
    sf::IntRect toSf(const IntRect &r) { return sf::IntRect{{r.position.x, r.position.y}, {r.size.x, r.size.y}}; }

    // The sprite flash (D67): the texel times the vertex colour, its rgb mixed
    // towards `flashColor` by `flash`, alpha kept.
    constexpr const char *kFlashFragmentShader = R"(
uniform sampler2D texture;
uniform float flash;
uniform vec3 flashColor;

void main()
{
    vec4 color = texture2D(texture, gl_TexCoord[0].xy) * gl_Color;
    gl_FragColor = vec4(mix(color.rgb, flashColor, flash), color.a);
}
)";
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
        // through Application's constructor to main()'s single top-level
        // boundary, which logs it once (see main.cpp) rather than twice.
        throw RendererInitException(
            std::format("SFMLRenderer: failed to create window ({}x{})", width, height));
    }

    window_->setFramerateLimit(config.frameRateLimit);
    // One KeyPressed per physical press: InputManager wants edges, not OS repeats.
    window_->setKeyRepeatEnabled(false);

    // After the window: shaders need its OpenGL context.
    if (!sf::Shader::isAvailable())
        LOG_WARNING("SFMLRenderer: shaders are not supported here; flashed sprites are drawn plain");
    else
    {
        auto shader = std::make_unique<sf::Shader>();
        if (shader->loadFromMemory(kFlashFragmentShader, sf::Shader::Type::Fragment))
        {
            shader->setUniform("texture", sf::Shader::CurrentTexture);
            flashShader_ = std::move(shader);
        }
        else
            LOG_WARNING("SFMLRenderer: the flash shader didn't compile; flashed sprites are drawn plain");
    }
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

void SFMLRenderer::drawSprite(const SpriteDraw &sprite)
{
    // RenderSystem::submit has resolved any texturePath to a handle.
    sf::Sprite sfSprite(resources_.storage().texture(sprite.texture));
    sfSprite.setTextureRect(toSf(sprite.textureRect));
    sfSprite.setScale(sf::Vector2f(sprite.scale, sprite.scale));

    const Vec2f topLeft = sprite.placement().position; // applies the anchor
    sfSprite.setPosition(sf::Vector2f(topLeft.x, topLeft.y));
    sf::RenderStates states;
    if (sprite.rotation != 0.f || sprite.mirrored || sprite.stretchX != 1.f)
    {
        // As SpriteDraw::turned; the transform added last is applied first.
        const sf::Vector2f pivot(sprite.pivot.x, sprite.pivot.y);
        if (sprite.mirrored)
            states.transform.scale(sf::Vector2f(-1.f, 1.f), pivot);
        states.transform.rotate(sf::degrees(sprite.rotation), pivot);
        states.transform.scale(sf::Vector2f(sprite.stretchX, 1.f), pivot);
    }
    if (sprite.flash > 0.f && flashShader_)
    {
        flashShader_->setUniform("flash", sprite.flash);
        const Color &color = sprite.flashColor;
        flashShader_->setUniform("flashColor", sf::Glsl::Vec3(static_cast<float>(color.r) / 255.f,
                                                              static_cast<float>(color.g) / 255.f,
                                                              static_cast<float>(color.b) / 255.f));
        states.shader = flashShader_.get();
    }
    window_->draw(sfSprite, states);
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

void SFMLRenderer::drawRing(const RingDraw &ring)
{
    // A strip of quads around the ring, its first pair of corners again at the end.
    static constexpr std::size_t kSegments = 96;
    sf::VertexArray strip(sf::PrimitiveType::TriangleStrip, 2 * (kSegments + 1));
    const sf::Color color = toSf(ring.color);
    for (std::size_t i = 0; i <= kSegments; ++i)
    {
        const float angle = 2.f * std::numbers::pi_v<float> * static_cast<float>(i % kSegments) /
                            static_cast<float>(kSegments);
        const sf::Vector2f direction(std::cos(angle), std::sin(angle));
        const sf::Vector2f center(ring.center.x, ring.center.y);
        strip[2 * i].position = center + direction * ring.innerRadius;
        strip[2 * i].color = color;
        strip[2 * i + 1].position = center + direction * ring.outerRadius;
        strip[2 * i + 1].color = color;
    }
    window_->draw(strip);
}

void SFMLRenderer::drawText(const ResolvedText &text)
{
    // Built per draw from plain data; the font is owned by the cache.
    sf::Text sfText(resources_.storage().font(text.font), text.text, text.characterSize);
    sfText.setFillColor(toSf(text.color));
    sfText.setOutlineThickness(text.outline.thickness);
    sfText.setOutlineColor(toSf(text.outline.color));
    sfText.setPosition(sf::Vector2f{text.position.x, text.position.y});
    sfText.setScale(sf::Vector2f{text.stretchX, 1.f});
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

} // namespace engine
