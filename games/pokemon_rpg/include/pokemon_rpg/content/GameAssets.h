#pragma once

#include <filesystem>
#include <memory>

namespace engine { class AssetDatabase; }

namespace pokemon_rpg
{
class ItemEffectRegistry;
class MotionRegistry;
class StepRegistry;

// ---------------------------------------------------------------------------
// GameAssets — the game's side of asset loading. The engine's AssetDatabase
// knows only the engine's kinds (Sheet, AnimationSet); this registers the RPG's
// and loads the game's asset files.
// The caller (Application, via PokemonGame::registerAssets) finalizes.
// ---------------------------------------------------------------------------
namespace GameAssets
{
    // Registers the game's kinds (Interaction, Item, Type, Move, Species and Tileset, which
    // loadFolder reads), each with its validator and reference checks
    // (finalize() reports every error at once). Call once, on a freshly constructed AssetDatabase. Tests use it
    // to load fixtures. Interaction steps are parsed and checked through
    // `steps`, item effects through `effects` and move motions through
    // `motions`; null means the built-in ones (withBuiltinSteps,
    // withBuiltinEffects, withBuiltinMotions). Tests pass their own to add
    // types.
    void registerSections(engine::AssetDatabase &assets, std::shared_ptr<const StepRegistry> steps = nullptr,
                          std::shared_ptr<const ItemEffectRegistry> effects = nullptr,
                          std::shared_ptr<const MotionRegistry> motions = nullptr);

    // registerSections, then loads every asset file found under assetRoot (D42).
    // Call once, on a freshly constructed AssetDatabase. Prefabs and scenes
    // need the finalized database: see SessionContent.
    void registerAndLoad(engine::AssetDatabase &assets, const std::filesystem::path &assetRoot);
}

} // namespace pokemon_rpg
