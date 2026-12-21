#pragma once

#include "engine/ecs/Registry.h"

#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/components/DirectionComponent.h"

#include <array>
#include <cmath>
#include <cstddef>

namespace engine
{
namespace DirectionSystem
{
    // Clockwise from RIGHT (atan2 angle 0), matching screen coords where +y is down.
    constexpr std::array<Direction, 8> kOctant = {
        Direction::RIGHT, Direction::DOWN_RIGHT, Direction::DOWN, Direction::DOWN_LEFT,
        Direction::LEFT, Direction::UP_LEFT, Direction::UP, Direction::UP_RIGHT};

    // The facing nearest to the way (x, y) points; not for (0, 0).
    inline Direction facingOf(float x, float y)
    {
        float degrees = std::atan2(y, x) * (180.f / 3.14159265f);
        if (degrees < 0.f)
            degrees += 360.f;
        return kOctant[static_cast<std::size_t>((degrees + 22.5f) / 45.f) % 8];
    }

    inline void update(Registry &registry)
    {
        registry.each<VelocityComponent, DirectionComponent>(
            [](EntityID, const VelocityComponent &velocity, DirectionComponent &direction)
        {
            if (velocity.vx == 0.f && velocity.vy == 0.f)
                return;
            direction.facing = facingOf(velocity.vx, velocity.vy);
        });
    }

}

} // namespace engine
