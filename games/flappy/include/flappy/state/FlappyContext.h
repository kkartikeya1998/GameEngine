#pragma once

#include "engine/resources/ResourceHandles.h"
#include "engine/services/EngineServices.h"

namespace engine { class EventBus; }
namespace engine { class Random; }

namespace flappy
{
class ScoreService;
struct FlappyConfig;
struct FlappyTuning;

// ---------------------------------------------------------------------------
// FlappyContext — what every Flappy state gets: the engine's services plus
// Flappy's own. Non-owning and cheap to copy. Application owns the engine
// services and FlappyGame owns the rest; both outlive every state (FlappyGame
// is destroyed after the state stack, see Application).
// ---------------------------------------------------------------------------
struct FlappyContext
{
    engine::EngineServices engine;
    const FlappyConfig &config;
    const FlappyTuning &tuning; // in the AssetDatabase, immutable after finalize
    engine::Random &random;
    engine::EventBus &events;
    ScoreService &score;
    engine::FontHandle font;            // the UI font, from engine.resources
};

} // namespace flappy
