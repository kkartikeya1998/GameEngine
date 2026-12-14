#pragma once
#include <filesystem>
#include <string>

// ---------------------------------------------------------------------------
// ContentManifest — what assets/game.json says (content/ContentManifestLoader).
// Plain data, so any layer can read it. Owned by PokemonGame, which outlives
// every state. Every other content file is found by its folder (D42).
// ---------------------------------------------------------------------------
struct ContentManifest
{
    static constexpr const char *kFile = "game.json"; // under the asset root

    std::string startScene;       // a scene id; checked by SessionContent::load
    std::string player;           // a prefab id; checked by SessionContent::load
    std::filesystem::path uiFont; // "fonts": {"ui": ...}, resolved under the asset root
};
