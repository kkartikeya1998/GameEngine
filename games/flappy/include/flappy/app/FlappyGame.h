#pragma once

#include <filesystem>
#include <memory>

#include "engine/core/IGame.h"
#include "engine/events/EventBus.h"
#include "engine/utility/Random.h"
#include "flappy/app/FileBestScoreStore.h"
#include "flappy/core/FlappyConfig.h"
#include "flappy/domain/ScoreService.h"

namespace flappy
{
// ---------------------------------------------------------------------------
// FlappyGame — Flappy's bootstrap for the engine's Application.
//
// Supplies the engine config (window = playfield, no tile sheet), registers
// the FlappyTuning section and loads tuning.json, and creates PlayState.
// Owns Flappy's services (config, random, event bus, best-score store, score
// service), which states reach through FlappyContext. Application owns this
// object and destroys it last, after every state. The bus is dispatched in
// onFrameEnd, after the states update and before they render.
// ---------------------------------------------------------------------------
class FlappyGame final : public engine::IGame
{
public:
    // config.seed is used as given; the app picks a random one.
    FlappyGame(FlappyConfig config, std::filesystem::path assetRoot, std::filesystem::path bestScoreFile);

    engine::EngineConfig config() const override;
    void registerAssets(engine::AssetDatabase &assets) override;
    // Throws AssetLoadException if the tuning has no "default" entry.
    std::unique_ptr<engine::IGameState> createInitialState(engine::EngineServices engine) override;
    void onFrameEnd(const engine::FrameTime &frameTime) override;

    const ScoreService &score() const { return score_; }
    engine::EventBus &events() { return events_; }

private:
    FlappyConfig config_;
    std::filesystem::path assetRoot_;
    engine::Random random_;   // after config_: seeded from it
    engine::EventBus events_;
    FileBestScoreStore store_;
    ScoreService score_;      // after store_: loads the best from it
};

} // namespace flappy
