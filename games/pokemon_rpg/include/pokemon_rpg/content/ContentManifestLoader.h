#pragma once
#include "pokemon_rpg/core/ContentManifest.h"

namespace engine { class IAssetResolver; }

namespace pokemon_rpg
{

// ---------------------------------------------------------------------------
// Reads assets/game.json (docs/04_assets/FORMAT.md §2):
//   { "startScene": "route_1", "player": "characters/player",
//     "fonts": { "ui": "assets://fonts/x.otf" },
//     "healthBar": { "size": [64, 4], "border": 1, "margin": 2, "easeRate": 1,
//                    "highAbove": 0.5, "midAbove": 0.2,
//                    "colors": { "border": [r, g, b], "background": [r, g, b, a],
//                                "high": ..., "mid": ..., "low": ... } },
//     "aimMarker": { "size": [10, 10], "color": [r, g, b, a] },
//     "experience": { "scale": 1 },
//     "battle": { "attackBuffer": 0.25, "hurtTime": 0.2, "hitFlash": 0.08, "attackers": 1, "circle": 1.25,
//                 "reserveCircle": 2, "rest": [1, 1.5], "slotWeights": [40, 30, 20, 10],
//                 "aimAheadLevel": 7, "areaMargin": 0.2 },
//     "evolution": { "fadeIn": 0.6, "swaps": 5, "firstInterval": 0.45, "speedUp": 0.8,
//                    "hold": 0.5, "fadeOut": 0.6 },
//     "cameraShake": { "strength": [2, 10], "fullAt": 0.5, "duration": 0.3 },
//     "dropBounce": { "height": 0.4, "airTime": 0.4, "bounces": 2, "speedKept": 0.6 },
//     "capture": { "item": "pokeball", "range": 4, "speed": 7, "arc": 0.25, "spin": 2, "flash": 0.5 },
//     "movement": { "playerSpeed": 128, "npcSpeed": 60, "sprintMultiplier": 1.5 },
//     "jump": { "height": 0.5, "airTime": 0.55, "low": 0.25, "buffer": 0.1, "recovery": 0.15 },
//     "shadow": { "sheet": "fx", "frame": "shadow" },
//     "playerHud": { "margin": [16, 16], "textSize": 22, "gap": 4, "hpBarSize": [160, 6],
//                    "barSize": [160, 4], "border": 1, "colors": { "text": ..., "border": ...,
//                    "background": ..., "fill": ... } },
//     "opponentList": { "margin": [16, 16], "textSize": 18, "gap": 3, "entryGap": 8,
//                       "barSize": [180, 4], "waitingAlpha": 0.45 },
//     "battleArea": { "lineWidth": 3, "colors": { "line": [r, g, b, a], "fill": ..., "outside": ... } } }
// The first three are required; "healthBar", "aimMarker", "experience",
// "battle", "evolution", "cameraShake", "dropBounce", "movement", "jump", "playerHud", "opponentList", "battleArea" and each of their keys are
// optional (the built-in values of their GameConfig.h structs otherwise). "shadow" is optional (no shadow
// without it), but given, both its keys are required and non-empty; so is "capture"
// (nothing can be thrown without it), whose "item" is required then. Nothing
// else is allowed. The font is resolved with `resolver`; the two ids, the
// thrown item and the shadow's sheet and frame are checked once prefabs and scenes are loaded.
// ---------------------------------------------------------------------------
namespace ContentManifestLoader
{
    // Loads ContentManifest::kFile under the resolver's root. Throws
    // AssetLoadException if it can't be read, or listing every problem as
    // "<file>: <path>: <message>".
    ContentManifest load(const engine::IAssetResolver &resolver);
}

} // namespace pokemon_rpg
