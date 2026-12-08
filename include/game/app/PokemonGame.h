#pragma once

#include "engine/core/IGame.h"
#include <filesystem>

#include "engine/events/EventBus.h"
#include "game/core/ContentManifest.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"

// ---------------------------------------------------------------------------
// PokemonGame — the RPG's bootstrap for engine::Application.
//
// Reads the content manifest under the asset root, supplies the engine config
// (derived from GameConfig and the manifest), registers the game's asset
// sections and the manifest's metadata files, and creates the first state.
// Owns the game-side services that states reference through GameContext
// (config, random, event bus, manifest). Application owns it and destroys it
// last, after every state.
// The bus is dispatched in OnFrameEnd, after every state has updated, so
// events are delivered each frame whichever state is on top (D5).
// ---------------------------------------------------------------------------
class PokemonGame final : public IGame
{
public:
    // Throws AssetLoadException if assetRoot has no valid manifest.json.
    explicit PokemonGame(std::filesystem::path assetRoot);

    EngineConfig Config() const override;
    void RegisterAssets(AssetDatabase &assets) override;
    // Throws AssetLoadException if a listed map fails MapLinks::checkAll.
    std::unique_ptr<IGameState> CreateInitialState(EngineServices engine) override;
    void OnFrameEnd(const FrameTime &frameTime) override;

    const GameConfig &config() const { return config_; }
    const ContentManifest &content() const { return content_; }
    EventBus &events() { return events_; }

private:
    GameConfig config_;
    std::filesystem::path assetRoot_;
    ContentManifest content_; // after assetRoot_: loaded from it
    Random random_;           // after config_: seeded from it
    EventBus events_;
};
