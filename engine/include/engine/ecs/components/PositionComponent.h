#pragma once

namespace engine
{
struct PositionComponent {
    float x = 0.f;
    float y = 0.f;

    PositionComponent() = default;
    PositionComponent(float x, float y) : x(x), y(y) {}
};

} // namespace engine
