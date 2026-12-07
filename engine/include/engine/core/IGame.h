#pragma once

#include <memory>

#include "engine/core/EngineConfig.h"
#include "engine/services/EngineServices.h"

class AssetDatabase;
class IGameState;

// ---------------------------------------------------------------------------
// IGame — what a game supplies to Application.
//
// Application calls the hooks in this order during its construction:
//   1. Config()              — window, frame cap, tile size, tile sheet.
//   2. RegisterAssets(db)    — register game sections and loadFile() them.
//                              Application calls finalize() afterwards.
//   3. CreateInitialState(e) — first state pushed onto the stack.
//
// Application holds the game by reference: the game object must outlive it.
// Game-owned services (e.g. an event queue that states reference) therefore
// outlive every state.
// ---------------------------------------------------------------------------
class IGame
{
public:
    virtual ~IGame() = default;

    virtual EngineConfig Config() const = 0;
    virtual void RegisterAssets(AssetDatabase &assets) = 0;
    virtual std::unique_ptr<IGameState> CreateInitialState(EngineServices engine) = 0;
};
