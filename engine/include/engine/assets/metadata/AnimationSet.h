#pragma once
#include <array>
#include <map>
#include <string>
#include <vector>
#include "engine/assets/IAssetResolver.h"
#include "engine/assets/JsonReader.h"
#include "engine/assets/metadata/Rows8.h"
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"

namespace engine
{
// ---------------------------------------------------------------------------
// AnimationSet — the named clips of one character ("animations/<id>.anim.json"):
//   { "pixelsPerTile": 64, "clips": {
//       "walk": { "image": "assets://...", "frame": [40, 40],
//                 "layout": "rows8", "durations": [4, 4] },
//       "idle": { "image": "assets://...", "frame": [256, 256], "columns": 20,
//                 "strips": { "down": 0, "right": 20 }, "durations": [6, 6] },
//       "attack": { "image": "assets://...", "frame": [64, 72], "layout": "rows8",
//                   "durations": [2, 4], "offset": [0, 21],
//                   "frameOffsets": [[0, 0], [0, -3]] },
//       "run":  { "copy": "walk", "speed": 2 } } }
//
// Both layouts and copies end up as the same Clip, so playback doesn't know
// which one the file used. A copy keeps its source's offsets.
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
        // Where the frame is drawn, in image px from the bottom centre (+y down):
        // the whole clip's offset, plus one per frame (empty, or one for each
        // frame), the same in every direction.
        Vec2f offset{};
        std::vector<Vec2f> frameOffsets;

        int frameCount() const { return static_cast<int>(durations.size()); }
        float duration(int frame) const;
        // Where `frame` starts, as a share of the clip's total duration: 0 for
        // the first frame (a frame past either end reads as the nearest one).
        float startOf(int frame) const;
        // The frame whose share of the total duration contains `progress`
        // (clamped to 0..1): frame k covers [startOf(k), startOf(k + 1)), and
        // 1 is the last frame. frameAt(startOf(k)) is k. For a driven clip
        // (AnimationComponent::drive).
        int frameAt(float progress) const;
        IntRect frameRect(Direction direction, int frame) const;
        // offset plus the frame's own; a frame past either end reads as the nearest one.
        Vec2f offsetOf(int frame) const;
    };

    int pixelsPerTile = 0; // image pixels that make one world tile
    float scale = 1.f;     // world pixels per image pixel (D43)
    std::map<std::string, Clip> clips;

    // tileSize is EngineConfig::tileSize.
    static AnimationSet read(JsonReader &in, const IAssetResolver &resolver, int tileSize);
};

} // namespace engine
