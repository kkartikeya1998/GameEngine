#pragma once

namespace engine
{
struct VelocityComponent {
    float vx = 0.f;
    float vy = 0.f;

    VelocityComponent() = default;
    VelocityComponent(float vx, float vy) : vx(vx), vy(vy) {}
};

} // namespace engine
