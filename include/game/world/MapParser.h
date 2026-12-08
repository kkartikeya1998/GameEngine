#pragma once

#include <filesystem>

#include "engine/assets/AssetError.h"
#include "engine/utility/Result.h"
#include "game/world/MapDescription.h"

// ---------------------------------------------------------------------------
// MapParser — reads one map JSON file into a MapDescription. Pure: it does
// not look ids up (MapSpawner does), so it can't tell an unknown tile or
// archetype from a known one.
//
// Errors carry the file path as assetId:
//   FileNotFound   the file can't be opened
//   ParseFailure   it is not valid JSON
//   SchemaMismatch a required key is missing or has the wrong type, the size
//                  is not positive, the tile count is not width * height, or
//                  an entry has both "interaction" and "giftInteraction"
// ---------------------------------------------------------------------------
namespace MapParser
{
    Result<MapDescription, AssetError> parseFile(const std::filesystem::path &path);
}
