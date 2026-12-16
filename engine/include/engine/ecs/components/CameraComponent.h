#pragma once

#include "engine/ecs/EntityID.h"

namespace engine
{
// ---------------------------------------------------------------------------
// CameraComponent — camera state on a camera entity. CameraSystem writes
// centerX/centerY each frame from the follow target's position; the owning
// state reads this component to build the CameraView it hands to
// RenderSystem. The creator sets viewWidth/viewHeight (world pixels).
// ---------------------------------------------------------------------------
struct CameraComponent {
    float centerX = 0.f;
    float centerY = 0.f;

    float viewWidth = 0.f;
    float viewHeight = 0.f;

    EntityID followTarget{};
    bool active = true;
};

} // namespace engine
