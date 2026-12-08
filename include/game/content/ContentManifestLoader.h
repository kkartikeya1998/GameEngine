#pragma once
#include <filesystem>

#include "game/core/ContentManifest.h"

class IAssetResolver;

// ---------------------------------------------------------------------------
// Reads assets/manifest.json:
//   { "metadata": ["assets://metadata/x.json", ...],         (load order)
//     "maps": [{"id": 1, "path": "assets://maps/a.json"}, ...],
//     "tileSheet": "assets://textures/tiles/x.png",
//     "fonts": {"ui": "assets://fonts/x.otf"} }
// Every path is resolved with `resolver`. The manifest is the only list of
// content files: nothing is found by scanning folders.
// ---------------------------------------------------------------------------
namespace ContentManifestLoader
{
    // "assets://manifest.json".
    inline constexpr const char *kManifestReference = "assets://manifest.json";

    // Loads `file` (default: the manifest under the resolver's root). Throws
    // AssetLoadException if it can't be read, or listing every problem: a
    // missing or mistyped key, a duplicate map id, or a listed file that
    // doesn't exist.
    ContentManifest load(const IAssetResolver &resolver, const std::filesystem::path &file);
    ContentManifest load(const IAssetResolver &resolver);
}
