#pragma once
#include "engine/ecs/Component.h"

struct PositionComponent : public Component {
    float x = 0.f;
    float y = 0.f;

    PositionComponent() = default;
    PositionComponent(float x, float y) : x(x), y(y) {}
};
