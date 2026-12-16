#include "engine/resources/ResourceCache.h"

#include <algorithm>
#include <format>

#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/Text.hpp>

#include "engine/assets/IAssetResolver.h"
#include "engine/logging/Logger.h"
#include "engine/utility/EngineExceptions.h"
#include "resources/ResourceStorage.h"

namespace engine
{
ResourceCache::ResourceCache(const IAssetResolver &resolver)
    : resolver_(resolver), storage_(std::make_unique<ResourceStorage>())
{
}

ResourceCache::~ResourceCache() = default;

float ResourceCache::textWidth(FontHandle font, std::string_view text, unsigned int characterSize) const
{
    if (!font.valid() || isPlaceholder(font) || text.empty())
        return 0.f;
    // Built the same way SFMLRenderer::drawText builds what it draws.
    const sf::Text measured(storage_->font(font), std::string(text), characterSize);
    float width = 0.f;
    for (const sf::Text::ShapedGlyph &shaped : measured.getShapedGlyphs())
        width = std::max(width, shaped.position.x + shaped.glyph.advance);
    return width;
}

TextureHandle ResourceCache::texture(std::string_view reference)
{
    if (auto it = texturesByReference_.find(reference); it != texturesByReference_.end())
        return it->second;

    const std::string path = resolver_.resolve(reference).generic_string();
    TextureHandle handle;
    if (auto it = texturesByPath_.find(path); it != texturesByPath_.end())
        handle = it->second;
    else
        handle = texturesByPath_.emplace(path, loadTexture(path)).first->second;

    texturesByReference_.emplace(std::string(reference), handle);
    return handle;
}

FontHandle ResourceCache::font(std::string_view reference)
{
    if (auto it = fontsByReference_.find(reference); it != fontsByReference_.end())
        return it->second;

    const std::string path = resolver_.resolve(reference).generic_string();
    FontHandle handle;
    if (auto it = fontsByPath_.find(path); it != fontsByPath_.end())
        handle = it->second;
    else
        handle = fontsByPath_.emplace(path, loadFont(path)).first->second;

    fontsByReference_.emplace(std::string(reference), handle);
    return handle;
}

Vec2u ResourceCache::textureSize(TextureHandle handle) const
{
    const sf::Vector2u size = storage_->texture(handle).getSize();
    return Vec2u{size.x, size.y};
}

TextureHandle ResourceCache::loadTexture(const std::string &path)
{
    ++fileLoads_;
    auto texture = std::make_unique<sf::Texture>();
    if (!texture->loadFromFile(path))
    {
        // Content, not an engine invariant: draw a placeholder rather than
        // lose the session. Logged once, since the reference now maps to the
        // placeholder and is never read again.
        LOG_ERROR(std::format("ResourceCache: failed to load texture {} - using placeholder", path));
        return placeholderTexture();
    }

    LOG_INFO(std::format("ResourceCache: loaded texture {}", path));
    storage_->textures.push_back(std::move(texture));
    return TextureHandle{static_cast<std::uint32_t>(storage_->textures.size())};
}

FontHandle ResourceCache::loadFont(const std::string &path)
{
    ++fileLoads_;
    auto font = std::make_unique<sf::Font>();
    if (!font->openFromFile(path))
    {
        LOG_ERROR(std::format("ResourceCache: failed to load font {} - text in it draws nothing", path));
        return placeholderFont();
    }

    LOG_INFO(std::format("ResourceCache: loaded font {}", path));
    storage_->fonts.push_back(std::move(font));
    return FontHandle{static_cast<std::uint32_t>(storage_->fonts.size())};
}

TextureHandle ResourceCache::placeholderTexture()
{
    if (placeholderTexture_.valid())
        return placeholderTexture_;

    // The traditional magenta/black "missing texture" checkerboard: visible
    // enough in game to get noticed and reported.
    constexpr unsigned kSize = 32;
    sf::Image image({kSize, kSize}, sf::Color::Black);
    for (unsigned y = 0; y < kSize; ++y)
        for (unsigned x = 0; x < kSize; ++x)
            if (((x / 8) + (y / 8)) % 2 == 0)
                image.setPixel({x, y}, sf::Color::Magenta);

    auto texture = std::make_unique<sf::Texture>();
    if (!texture->loadFromImage(image))
    {
        // An in-memory image that won't upload means the graphics context
        // itself is broken: a renderer failure, not a content problem.
        throw RendererInitException("ResourceCache: failed to create the placeholder texture");
    }
    storage_->textures.push_back(std::move(texture));
    placeholderTexture_ = TextureHandle{static_cast<std::uint32_t>(storage_->textures.size())};
    return placeholderTexture_;
}

FontHandle ResourceCache::placeholderFont()
{
    if (!placeholderFont_.valid())
    {
        // An empty sf::Font has no glyphs, so text drawn with it is invisible.
        storage_->fonts.push_back(std::make_unique<sf::Font>());
        placeholderFont_ = FontHandle{static_cast<std::uint32_t>(storage_->fonts.size())};
    }
    return placeholderFont_;
}

} // namespace engine
