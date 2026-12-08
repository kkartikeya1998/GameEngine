#include "engine/render/atlases/Atlas.h"
#include "engine/utility/EngineExceptions.h"
#include "engine/resources/ResourceCache.h"

Atlas::Atlas(ResourceCache& resources, const std::filesystem::path& spritesheet_path)
    : texture_(resources.texture(spritesheet_path.generic_string()))
{
    if (resources.isPlaceholder(texture_)) {
        // Mandatory startup resource — every tile drawn through this atlas
        // depends on this spritesheet, same category as AssetDatabase's
        // metadata loads. The cache has logged the failed read; main.cpp's
        // top-level boundary logs this exception.
        throw AssetLoadException("Atlas: failed to load spritesheet: " + spritesheet_path.string());
    }
}
