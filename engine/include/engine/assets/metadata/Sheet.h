#pragma once
#include <map>
#include <string>
#include "engine/assets/IAssetResolver.h"
#include "engine/assets/JsonReader.h"
#include "engine/math/Rect.h"

namespace engine
{
// ---------------------------------------------------------------------------
// Sheet — one image with named frames ("sheets/<id>.sheet.json"):
//   { "image": "assets://...", "pixelsPerTile": 256,
//     "frames": { "tree_medium": [725, 1045, 360, 400] } }
// ---------------------------------------------------------------------------
struct Sheet
{
    std::string imagePath; // resolved file path
    int pixelsPerTile = 0; // image pixels that make one world tile
    float scale = 1.f;     // world pixels per image pixel (D43)
    std::map<std::string, IntRect> frames;

    // tileSize is EngineConfig::tileSize.
    static Sheet read(JsonReader &in, const IAssetResolver &resolver, int tileSize);
};

} // namespace engine
