#pragma once
#include <array>
#include <map>
#include <string>
#include <vector>
#include "engine/assets/IAssetResolver.h"
#include "engine/assets/JsonReader.h"
#include "engine/assets/metadata/Rows8.h"
#include "engine/math/Rect.h"

namespace engine
{
// ---------------------------------------------------------------------------
// AnimationSet — the named clips of one character ("animations/<id>.anim.json"):
//   { "pixelsPerTile": 64, "clips": {
//       "walk": { "image": "assets://...", "frame": [40, 40],
//                 "layout": "rows8", "durations": [4, 4] },
//       "idle": { "image": "assets://...", "frame": [256, 256], "columns": 20,
//                 "strips": { "down": 0, "right": 20 }, "durations": [6, 6] },
//       "run":  { "copy": "walk", "speed": 2 } } }
//
// Both layouts and copies end up as the same Clip, so playback doesn't know
// which one the file used.
// ---------------------------------------------------------------------------
struct AnimationSet
{
    // Valid clips have at least one frame. Each direction has the same number
    // of frames; a frame past either end reads as the nearest one.
    struct Clip
    {
        std::string imagePath; // resolved file path
        Vec2i frameSize;
        std::vector<float> durations; // seconds, one per frame
        bool loop = true;
        int columns = 1;                          // frames per row of the image
        std::array<int, Rows8::kRows> firstFrames{}; // index in the image's grid, by Rows8::rowFor

        int frameCount() const { return static_cast<int>(durations.size()); }
        float duration(int frame) const;
        IntRect frameRect(Direction direction, int frame) const;
    };

    int pixelsPerTile = 0; // image pixels that make one world tile
    float scale = 1.f;     // world pixels per image pixel (D43)
    std::map<std::string, Clip> clips;

    // tileSize is EngineConfig::tileSize.
    static AnimationSet read(JsonReader &in, const IAssetResolver &resolver, int tileSize);
};

} // namespace engine
