#pragma once

#include <memory>
#include <vector>

#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/Texture.hpp>

#include "engine/resources/ResourceHandles.h"
#include "engine/utility/Assert.h"

namespace engine
{
// ---------------------------------------------------------------------------
// ResourceStorage — the SFML objects behind ResourceCache's handles. Engine-
// private (engine/src): only the cache and the SFML render backend include
// it, so no public engine header names an SFML resource type (D34).
// Slot i holds handle id i + 1; unique_ptr keeps addresses stable, so
// queued text can borrow a font until endFrame.
// ---------------------------------------------------------------------------
struct ResourceStorage
{
    std::vector<std::unique_ptr<sf::Texture>> textures;
    std::vector<std::unique_ptr<sf::Font>> fonts;

    const sf::Texture &texture(TextureHandle handle) const
    {
        ENGINE_ASSERT_MSG(handle.valid() && handle.id <= textures.size(), "ResourceStorage: invalid texture handle");
        return *textures[handle.id - 1];
    }

    const sf::Font &font(FontHandle handle) const
    {
        ENGINE_ASSERT_MSG(handle.valid() && handle.id <= fonts.size(), "ResourceStorage: invalid font handle");
        return *fonts[handle.id - 1];
    }
};

} // namespace engine
