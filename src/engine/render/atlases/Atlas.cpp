#include "engine/render/atlases/Atlas.h"
#include "engine/utility/EngineExceptions.h"
#include "engine/logging/Logger.h"

Atlas::Atlas(const std::filesystem::path& spritesheet_path)
{
    LOG_INFO("Loading texture from: " + spritesheet_path.string());
    texture_ = std::make_unique<sf::Texture>();
    if (!texture_->loadFromFile(spritesheet_path)) {
        // Mandatory startup resource — every tile/entity drawn through this
        // atlas depends on this spritesheet existing, same category as
        // AssetDatabase's metadata loads. Thrown with full context, not
        // logged here too, so main.cpp's single top-level boundary logs it
        // exactly once.
        throw AssetLoadException("Atlas: failed to load spritesheet: " + spritesheet_path.string());
    }
}
