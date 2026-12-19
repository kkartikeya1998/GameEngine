#pragma once

#include "engine/render/RenderSystem.h"
#include "engine/time/FrameTime.h"

namespace engine
{
class IGameState
{
public:
    virtual ~IGameState() = default;
    virtual void onEnter() {}
    virtual void onExit() {}
    virtual void update(const FrameTime &frameTime) = 0;
    // Once per frame instead of update while a state above blocks it
    // (blocksUpdateBelow): for what may go on in a frozen state that still shows.
    // `stilled` is the blocking state's stillsBelow().
    virtual void updateBlocked(const FrameTime &, bool /*stilled*/) {}
    virtual void render(RenderSystem &renderSystem, const FrameTime &frameTime) = 0;

    virtual bool blocksUpdateBelow() const { return true; }
    // Asked only of a state that blocks updates: whether the states it freezes
    // should hold entirely, and not even let what has begun play out.
    virtual bool stillsBelow() const { return false; }
    virtual bool blocksRenderBelow() const { return false; }
};

} // namespace engine
