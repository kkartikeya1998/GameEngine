#pragma once

#include "engine/math/Vec2.h"

struct PlayerControlComponent
{
    Vec2f move{0.f, 0.f};

    bool sprinting = false;
    bool jumpRequested = false;
    bool interactRequested = false;
};