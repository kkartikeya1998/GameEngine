#pragma once
#include "engine/ecs/components/DirectionComponent.h"

namespace engine
{
// The "rows8" sheet layout: one row of frames per direction, clockwise from
// down (the layout of the PMD sprite sheets).
namespace Rows8
{
    inline constexpr int kRows = 8;

    constexpr int rowFor(Direction direction)
    {
        switch (direction)
        {
            case Direction::DOWN:       return 0;
            case Direction::DOWN_RIGHT: return 1;
            case Direction::RIGHT:      return 2;
            case Direction::UP_RIGHT:   return 3;
            case Direction::UP:         return 4;
            case Direction::UP_LEFT:    return 5;
            case Direction::LEFT:       return 6;
            case Direction::DOWN_LEFT:  return 7;
            case Direction::NONE:       return 0; // no facing yet: down
        }
        return 0;
    }
}

} // namespace engine
