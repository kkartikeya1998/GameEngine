#pragma once

#include <filesystem>
#include <memory>

class AssetDatabase;
class ItemEffectRegistry;
class StepRegistry;

// ---------------------------------------------------------------------------
// GameAssets — the game's side of asset loading. The engine's AssetDatabase
// knows only the engine's kinds (Sheet, AnimationSet); this registers the RPG's
// and loads the game's asset files.
// The caller (Application, via PokemonGame::RegisterAssets) finalizes.
// ---------------------------------------------------------------------------
namespace GameAssets
{
    // Registers the game's kinds (Interaction, Item, Type, Species and Tileset, which
    // loadFolder reads), each with its validator and reference checks
    // (finalize() reports every error at once). Call once, on a freshly constructed AssetDatabase. Tests use it
    // to load fixtures. Interaction steps are parsed and checked through
    // `steps` and item effects through `effects`; null means the built-in
    // ones (withBuiltinSteps, withBuiltinEffects). Tests pass their own to add
    // types.
    void registerSections(AssetDatabase &assets, std::shared_ptr<const StepRegistry> steps = nullptr,
                          std::shared_ptr<const ItemEffectRegistry> effects = nullptr);

    // registerSections, then loads every asset file found under assetRoot (D42).
    // Call once, on a freshly constructed AssetDatabase. Prefabs and scenes
    // need the finalized database: see SessionContent.
    void registerAndLoad(AssetDatabase &assets, const std::filesystem::path &assetRoot);
}
