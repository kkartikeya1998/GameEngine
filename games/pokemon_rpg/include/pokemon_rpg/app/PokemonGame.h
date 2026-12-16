#pragma once

#include "engine/core/IGame.h"
#include <filesystem>
#include <optional>

#include "engine/ecs/ComponentRegistry.h"
#include "engine/events/EventBus.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/core/Random.h"
#include "pokemon_rpg/session/SessionContent.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// PokemonGame — the RPG's bootstrap for engine::Application.
//
// Reads game.json under the asset root, supplies the engine config (derived
// from GameConfig), registers the game's asset sections and loads the asset
// files, then the prefabs and scenes, and creates the first state.
// Owns the game-side services that states reference through GameContext
// (config, random, event bus, manifest, prefabs and scenes), and the registry
// of the components a prefab may use. Application owns it and destroys it last, after every state.
// The bus is dispatched in onFrameEnd, after every state has updated, so
// events are delivered each frame whichever state is on top (D5).
// ---------------------------------------------------------------------------
class PokemonGame final : public engine::IGame
{
public:
    // Throws AssetLoadException if assetRoot has no valid game.json.
    explicit PokemonGame(std::filesystem::path assetRoot);

    engine::EngineConfig config() const override;
    void registerAssets(engine::AssetDatabase &assets) override;
    // Loads the prefabs and scenes. Throws AssetLoadException if any is broken.
    std::unique_ptr<engine::IGameState> createInitialState(engine::EngineServices engine) override;
    void onFrameEnd(const engine::FrameTime &frameTime) override;

    const GameConfig &gameConfig() const { return config_; }
    const ContentManifest &content() const { return content_; }
    // The engine's and the game's components, by name.
    const engine::ComponentRegistry &components() const { return components_; }
    engine::EventBus &events() { return events_; }

private:
    GameConfig config_;
    std::filesystem::path assetRoot_;
    ContentManifest content_; // after assetRoot_: loaded from it
    Random random_;           // after config_: seeded from it
    engine::ComponentRegistry components_; // after random_: its spawn functions refer to it
    // After components_, which it refers to. Empty until createInitialState, the
    // first hook with a finalized AssetDatabase.
    std::optional<SessionContent> sessionContent_;
    engine::EventBus events_;
};

} // namespace pokemon_rpg
