#pragma once

class AssetDatabase;

// ---------------------------------------------------------------------------
// GameAssets — the game's side of asset loading. The engine's AssetDatabase
// knows only engine metadata (Render, Collision, Animation, archetypes);
// this registers the RPG sections, loads the game's metadata files and
// finalizes the database.
// ---------------------------------------------------------------------------
namespace GameAssets
{
    // Call once, on a freshly constructed AssetDatabase.
    // Throws AssetLoadException if a metadata file can't be loaded.
    void registerAndLoad(AssetDatabase &assets);
}
