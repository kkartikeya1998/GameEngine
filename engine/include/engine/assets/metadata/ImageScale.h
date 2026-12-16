#pragma once

namespace engine
{
// World pixels per image pixel, for an image in which `pixelsPerTile` pixels
// make one world tile of `tileSize` pixels (EngineConfig::tileSize). 1 for a
// size <= 0, which the readers report as an error.
inline float imageScale(int pixelsPerTile, int tileSize)
{
    return pixelsPerTile > 0 ? static_cast<float>(tileSize) / static_cast<float>(pixelsPerTile) : 1.f;
}

} // namespace engine
