#pragma once

#include <memory>

class AssetDatabase;
class ItemEffectRegistry;
class StepRegistry;
struct ContentManifest;

// ---------------------------------------------------------------------------
// GameAssets — the game's side of asset loading. The engine's AssetDatabase
// knows only engine metadata (Render, Collision, Animation, archetypes);
// this registers the RPG sections and loads the game's metadata files.
// The caller (Application, via PokemonGame::RegisterAssets) finalizes.
// ---------------------------------------------------------------------------
namespace GameAssets
{
    // Registers the RPG sections (PmdAnimation, Interaction, Item), each with
    // its validator and reference checks, the Tileset files (only loadFolder
    // reads them), and the RPG archetype fields
    // (ArchetypeFields.h) with theirs (finalize() reports every error at
    // once). Call once, on a freshly constructed AssetDatabase. Tests use it
    // to load fixtures. Interaction steps are parsed and checked through
    // `steps` and item effects through `effects`; null means the built-in
    // ones (withBuiltinSteps, withBuiltinEffects). Tests pass their own to add
    // types.
    void registerSections(AssetDatabase &assets, std::shared_ptr<const StepRegistry> steps = nullptr,
                          std::shared_ptr<const ItemEffectRegistry> effects = nullptr);

    // registerSections, then loads the manifest's metadata files in order.
    // Call once, on a freshly constructed AssetDatabase.
    // Throws AssetLoadException if a metadata file can't be loaded.
    void registerAndLoad(AssetDatabase &assets, const ContentManifest &manifest);
}
