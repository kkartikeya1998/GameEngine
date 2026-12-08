#include "engine/resources/ResourceCache.h"

#include <format>

#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/Texture.hpp>

#include "engine/assets/IAssetResolver.h"
#include "engine/logging/Logger.h"
#include "engine/utility/Assert.h"
#include "engine/utility/EngineExceptions.h"

ResourceCache::ResourceCache(const IAssetResolver &resolver)
    : resolver_(resolver)
{
}

ResourceCache::~ResourceCache() = default;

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

const sf::Texture &ResourceCache::get(TextureHandle handle) const
{
    ENGINE_ASSERT_MSG(handle.valid() && handle.id <= textures_.size(), "ResourceCache: invalid texture handle");
    return *textures_[handle.id - 1];
}

const sf::Font &ResourceCache::get(FontHandle handle) const
{
    ENGINE_ASSERT_MSG(handle.valid() && handle.id <= fonts_.size(), "ResourceCache: invalid font handle");
    return *fonts_[handle.id - 1];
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
    textures_.push_back(std::move(texture));
    return TextureHandle{static_cast<std::uint32_t>(textures_.size())};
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
    fonts_.push_back(std::move(font));
    return FontHandle{static_cast<std::uint32_t>(fonts_.size())};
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
    textures_.push_back(std::move(texture));
    placeholderTexture_ = TextureHandle{static_cast<std::uint32_t>(textures_.size())};
    return placeholderTexture_;
}

FontHandle ResourceCache::placeholderFont()
{
    if (!placeholderFont_.valid())
    {
        // An empty sf::Font has no glyphs, so text drawn with it is invisible.
        fonts_.push_back(std::make_unique<sf::Font>());
        placeholderFont_ = FontHandle{static_cast<std::uint32_t>(fonts_.size())};
    }
    return placeholderFont_;
}
