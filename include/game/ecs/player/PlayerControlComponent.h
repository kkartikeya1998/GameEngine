#pragma once

#include "engine/math/Vec2.h"
#include "engine/ecs/Component.h"

struct PlayerControlComponent : public Component
{
    Vec2f move{0.f, 0.f};

    bool sprinting = false;
    bool jumpRequested = false;
    bool interactRequested = false;
};