#pragma once

#include <memory>

#include "engine/core/EngineConfig.h"
#include "engine/services/EngineServices.h"
#include "engine/time/FrameTime.h"

namespace engine
{
class AssetDatabase;
class IGameState;

// ---------------------------------------------------------------------------
// IGame — what a game supplies to Application.
//
// Application owns the game and calls the hooks in this order:
//   1. Config()              — window, frame cap, tile size, fixed step.
//   2. RegisterAssets(db)    — register game sections and loadFile() them.
//                              Application calls finalize() afterwards.
//   3. CreateInitialState(e) — first state pushed onto the stack.
//   4. OnFrameEnd(ft)        — every frame, after the states update and
//                              before they render.
//   5. OnShutdown()          — once, after every state's OnExit has run.
// ---------------------------------------------------------------------------
class IGame
{
public:
    virtual ~IGame() = default;

    virtual EngineConfig Config() const = 0;
    virtual void RegisterAssets(AssetDatabase &assets) = 0;
    virtual std::unique_ptr<IGameState> CreateInitialState(EngineServices engine) = 0;

    virtual void OnFrameEnd(const FrameTime &) {}
    virtual void OnShutdown() {}
};

} // namespace engine
