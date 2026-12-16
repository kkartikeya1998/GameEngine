#pragma once

#include <string>
#include "engine/ecs/components/DirectionComponent.h"

namespace engine
{
inline std::string toString(Direction direction) {
    switch (direction) {
        case Direction::UP:    return "up";
        case Direction::UP_RIGHT: return "up_right";
        case Direction::RIGHT: return "right";
        case Direction::DOWN_RIGHT: return "down_right";
        case Direction::DOWN:  return "down";
        case Direction::DOWN_LEFT: return "down_left";
        case Direction::LEFT:  return "left";
        case Direction::UP_LEFT: return "up_left";
        case Direction::NONE:  return "down"; // fallback facing
    }
    return "down";
}

} // namespace engine
