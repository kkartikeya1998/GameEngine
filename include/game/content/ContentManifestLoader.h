#pragma once
#include "game/core/ContentManifest.h"

class IAssetResolver;

// ---------------------------------------------------------------------------
// Reads assets/game.json (docs/assets/FORMAT.md §2):
//   { "startScene": "route_1", "player": "characters/player",
//     "fonts": { "ui": "assets://fonts/x.otf" } }
// All of it is required and nothing else is allowed. The font is resolved with
// `resolver`; the two ids are checked once prefabs and scenes are loaded.
// ---------------------------------------------------------------------------
namespace ContentManifestLoader
{
    // Loads ContentManifest::kFile under the resolver's root. Throws
    // AssetLoadException if it can't be read, or listing every problem as
    // "<file>: <path>: <message>".
    ContentManifest load(const IAssetResolver &resolver);
}
