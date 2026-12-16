#pragma once

#include "engine/render/RenderSystem.h"
#include "engine/time/FrameTime.h"

namespace engine
{
class IGameState
{
public:
    virtual ~IGameState() = default;
    virtual void OnEnter() {}
    virtual void OnExit() {}
    virtual void Update(const FrameTime &frameTime) = 0;
    virtual void Render(RenderSystem &renderSystem, const FrameTime &frameTime) = 0;

    virtual bool BlocksUpdateBelow() const { return true; }
    virtual bool BlocksRenderBelow() const { return false; }
};

} // namespace engine
