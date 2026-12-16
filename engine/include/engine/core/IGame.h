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
//   1. config()              — window, frame cap, tile size, fixed step.
//   2. registerAssets(db)    — register game sections and loadFile() them.
//                              Application calls finalize() afterwards.
//   3. createInitialState(e) — first state pushed onto the stack.
//   4. onFrameEnd(ft)        — every frame, after the states update and
//                              before they render.
//   5. onShutdown()          — once, after every state's onExit has run.
// ---------------------------------------------------------------------------
class IGame
{
public:
    virtual ~IGame() = default;

    virtual EngineConfig config() const = 0;
    virtual void registerAssets(AssetDatabase &assets) = 0;
    virtual std::unique_ptr<IGameState> createInitialState(EngineServices engine) = 0;

    virtual void onFrameEnd(const FrameTime &) {}
    virtual void onShutdown() {}
};

} // namespace engine
