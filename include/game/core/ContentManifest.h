#pragma once
#include <filesystem>
#include <vector>

// One map the manifest lists: its id and file (resolved path).
struct MapRef
{
    int id = 0;
    std::filesystem::path path;
};

// ---------------------------------------------------------------------------
// ContentManifest — what assets/manifest.json lists, every path resolved
// under the asset root (content/ContentManifestLoader). Plain data, so any
// layer can read it. Owned by PokemonGame, which outlives every state.
// ---------------------------------------------------------------------------
struct ContentManifest
{
    std::vector<std::filesystem::path> metadata; // in load order
    std::vector<MapRef> maps;                    // ids are unique
    std::filesystem::path tileSheet;             // grid tiles (EngineConfig::tileSheetPath)
    std::filesystem::path uiFont;                // "fonts": {"ui": ...}
};
